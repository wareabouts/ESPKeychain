#pragma once
#include "Update.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>

namespace ota {
constexpr uint32_t slotBytes=0x1e0000;
constexpr size_t manifestLimit=352;
constexpr uint32_t maxBuild=999999;
constexpr char origin[]="https://wareabouts.github.io/ESPKeychain/updates/";

struct Release {
  uint32_t version=0, bytes=0;
  uint8_t digest[32]={};
  Notes notes{};
};

// Parse a bounded, canonical message. Neither a URL nor a file path can
// be supplied by a release. The signature covers everything through LF.
inline bool number(const char*& p,const char* end,uint32_t& result,uint32_t max) {
  if (p==end || *p<'1' || *p>'9') return false;
  result=0;
  while (p<end && *p>='0' && *p<='9') {
    result=result*10+unsigned(*p++-'0');
    if (result>max) return false;
  }
  return p<end && *p++=='|';
}

inline bool fromHex(const char* p,size_t n,uint8_t* out) {
  for (size_t i=0;i<n;++i) {
    unsigned value=0;
    for (int k=0;k<2;++k) {
      const char c=*p++;
      if (c>='0' && c<='9') value=16*value+(c-'0');
      else if (c>='a' && c<='f') value=16*value+10+(c-'a');
      else return false;
    }
    out[i]=uint8_t(value);
  }
  return true;
}

template<class Verify>
bool parse(const char* data,size_t n,Release& release,Verify verify) {
  if (!supported || !n || n>manifestLimit || data[n-1]!='\n') return false;
  char prefix[48];
  const int len=snprintf(prefix,sizeof prefix,"ESPKeychain-C6-v1|%s|",profile);
  if (len<=0 || size_t(len)>=n || memcmp(data,prefix,len)) return false;
  const char* p=data+len;
  const char* end=data+n-1;
  Release candidate;
  if (!number(p,end,candidate.version,maxBuild) ||
      !number(p,end,candidate.bytes,slotBytes) || candidate.bytes<1024 ||
      end-p<65 || p[64]!='\n' || !fromHex(p,32,candidate.digest)) return false;
  p+=65;
  // The publisher breaks the notes into OLED lines. All of them, including
  // their newlines, must be authenticated before the user sees the offer.
  size_t row=0;
  while (const auto* lf=static_cast<const char*>(memchr(p,'\n',size_t(end-p)))) {
    const size_t width=lf-p;
    if (!width || width>=sizeof candidate.notes.lines[0] || row>=4 ||
        *p==' ' || p[width-1]==' ') return false;
    for (size_t i=0;i<width;++i)
      if (!p[i] || !strchr("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.:/-+!<>% ",p[i])) return false;
    memcpy(candidate.notes.lines[row++],p,width);
    p=lf+1;
  }
  if (!row) return false;
  uint8_t sig[72];
  const size_t hexLen=end-p;
  if (hexLen<16 || hexLen>sizeof(sig)*2 || hexLen%2 || !fromHex(p,hexLen/2,sig) ||
      !verify(reinterpret_cast<const uint8_t*>(data),size_t(p-data),sig,hexLen/2)) return false;
  release=candidate;
  return true;
}

// Both physical slots must match the published device layout, even when
// a small image would happen to fit in a stock Arduino partition.
inline bool paired(uint32_t here,uint32_t hereSize,uint32_t there,uint32_t thereSize) {
  return hereSize==slotBytes && thereSize==slotBytes &&
    ((here==0x10000 && there==0x1f0000) || (here==0x1f0000 && there==0x10000));
}

inline bool adequatePower(unsigned mv,bool usb) {
  // Require a live USB host if the switched divider has no reading.
  return mv ? mv>=3750 : usb;
}
} // namespace ota
