#pragma once
// Pure licence logic (no JUCE, no network) - shared by LicenseManager,
// LicenseVerify and the standalone tests.
//
// Licence keys are Ed25519-signed and sold through Payhip:
// tools/keygen.py generates a pool of keys, Payhip delivers one per
// purchase. Key format (v1.0.1, fits Payhip's 100-char key limit):
//   "MWT2." + base64url(serial[4] big-endian || signature[64])  (96 chars)
//   signed message = "TUNE|MWT-000001|3"  (product | serial | activations)
// The plugin embeds only the Ed25519 public key (LicensePublicKey.h)
// and verifies signatures fully offline (Ed25519.h).
#include <string>
#include <vector>
#include <cstdint>
#include <algorithm>
#include <cmath>
#include "LicenseConfig.h"

namespace mwtune::licenselogic {

// ---------- small helpers ----------
inline std::string trim(const std::string& s){
    size_t a=s.find_first_not_of(" \t\r\n"); if(a==std::string::npos) return "";
    size_t b=s.find_last_not_of(" \t\r\n"); return s.substr(a,b-a+1);
}
// Removes every whitespace character (pasted keys may be line-wrapped).
inline std::string stripWhitespace(const std::string& s){
    std::string o; o.reserve(s.size());
    for(char c:s) if(c!=' '&&c!='\t'&&c!='\r'&&c!='\n') o+=c;
    return o;
}
inline std::string bytesToHex(const std::vector<uint8_t>& b){
    static const char* h="0123456789abcdef"; std::string o; o.reserve(b.size()*2);
    for(uint8_t v:b){ o+=h[v>>4]; o+=h[v&15]; } return o;
}
inline bool hexToBytes(const std::string& hex,std::vector<uint8_t>& out){
    out.clear(); if(hex.size()%2) return false;
    auto val=[](char c)->int{ if(c>='0'&&c<='9')return c-'0'; if(c>='a'&&c<='f')return c-'a'+10; if(c>='A'&&c<='F')return c-'A'+10; return -1; };
    for(size_t i=0;i<hex.size();i+=2){ int hi=val(hex[i]),lo=val(hex[i+1]); if(hi<0||lo<0) return false; out.push_back((uint8_t)((hi<<4)|lo)); }
    return true;
}

// ---------- base64url ----------
inline bool base64UrlDecode(const std::string& in,std::vector<uint8_t>& out){
    out.clear();
    auto val=[](char c)->int{
        if(c>='A'&&c<='Z')return c-'A'; if(c>='a'&&c<='z')return c-'a'+26;
        if(c>='0'&&c<='9')return c-'0'+52; if(c=='-')return 62; if(c=='_')return 63; return -1; };
    int acc=0, bits=0;
    for(char c:in){
        if(c=='=') break;
        int v=val(c); if(v<0) return false;
        acc=(acc<<6)|v; bits+=6;
        if(bits>=8){ bits-=8; out.push_back((uint8_t)((acc>>bits)&0xff)); }
    }
    return true;
}
inline std::string base64UrlEncode(const std::vector<uint8_t>& data){
    static const char* t="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string o; int acc=0,bits=0;
    for(uint8_t b:data){ acc=(acc<<8)|b; bits+=8; while(bits>=6){ bits-=6; o+=t[(acc>>bits)&63]; } }
    if(bits>0) o+=t[(acc<<(6-bits))&63];
    return o;
}
inline std::string base64UrlEncode(const std::string& s){
    return base64UrlEncode(std::vector<uint8_t>(s.begin(),s.end()));
}

// ---------- key format MWT2 ----------
inline std::string serialString(uint32_t serial){
    std::string num=std::to_string(serial);
    if(num.size()<6) num=std::string(6-num.size(),'0')+num;
    return "MWT-"+num;
}
inline std::string signedMessage(uint32_t serial){
    return std::string(licenseconfig::PRODUCT_CODE)+"|"+serialString(serial)
         + "|"+std::to_string(licenseconfig::MAX_ACTIVATIONS);
}
// Builds a key string from a serial + 64-byte Ed25519 signature.
inline std::string buildLicenseKey(uint32_t serial,const uint8_t signature[64]){
    std::vector<uint8_t> raw;
    raw.push_back((uint8_t)(serial>>24)); raw.push_back((uint8_t)(serial>>16));
    raw.push_back((uint8_t)(serial>>8));  raw.push_back((uint8_t)serial);
    raw.insert(raw.end(),signature,signature+64);
    return "MWT2."+base64UrlEncode(raw);
}

struct ParsedKey {
    bool ok=false;
    std::string error;            // "format" | "encoding" | "serial" | "signature"
    std::string product;          // always licenseconfig::PRODUCT_CODE when ok
    std::string serial;           // "MWT-000001"
    uint32_t serialNumber=0;
    int activations=0;
    std::string message;          // signed message rebuilt from the serial
    std::vector<uint8_t> signature; // 64 bytes
};
inline ParsedKey parseLicenseKey(const std::string& keyIn){
    ParsedKey r;
    std::string key=stripWhitespace(keyIn);
    const std::string prefix="MWT2.";
    if(key.rfind(prefix,0)!=0){ r.error="format"; return r; }
    std::string body=key.substr(prefix.size());
    std::vector<uint8_t> raw;
    if(!base64UrlDecode(body,raw)||raw.size()!=68){ r.error="encoding"; return r; }
    // canonical form only (rejects truncated / re-padded variants)
    if(base64UrlEncode(raw)!=body){ r.error="encoding"; return r; }
    r.serialNumber=((uint32_t)raw[0]<<24)|((uint32_t)raw[1]<<16)|((uint32_t)raw[2]<<8)|(uint32_t)raw[3];
    if(r.serialNumber<1||r.serialNumber>999999){ r.error="serial"; return r; }
    r.signature.assign(raw.begin()+4,raw.end());
    r.product=licenseconfig::PRODUCT_CODE;
    r.serial=serialString(r.serialNumber);
    r.activations=licenseconfig::MAX_ACTIVATIONS;
    r.message=signedMessage(r.serialNumber);
    r.ok=true; return r;
}

// ---------- trial / activation helpers ----------
inline int trialDaysLeft(double firstRunEpoch,double nowEpoch,int trialDays=licenseconfig::TRIAL_DAYS){
    if(firstRunEpoch<=0) return trialDays;
    double elapsed=(nowEpoch-firstRunEpoch)/86400.0;
    return std::max(0, trialDays-(int)std::floor(elapsed));
}
inline bool activationCountAllowed(int uses,int maxAct=licenseconfig::MAX_ACTIVATIONS){ return uses<=maxAct; }

} // namespace mwtune::licenselogic
