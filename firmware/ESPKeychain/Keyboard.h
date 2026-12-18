#pragma once
#include "Aim.h"
#include "TypeFont.h"
#include <stdio.h>

// Only the caller owns typed text. Each nonzero key is either its printable
// ASCII byte, or one of the four controls below the character rows.
class Keyboard {
  using Screen = keychain::Screen;
  enum : char { none, shiftKey, pageKey, deleteKey, submitKey };
  static constexpr int top=38, rowHeight=17, controls=top+4*rowHeight;
  static constexpr int edges[]={0,26,49,83,101,128};
  static constexpr char actions[]={shiftKey,pageKey,' ',deleteKey,submitKey};
  bool secret=false, upper=false, symbols=false;

  const char* row(int i) const {
    static constexpr const char* letters[]={"1234567890","qwertyuiop","asdfghjkl-","zxcvbnm._@"};
    static constexpr const char* marks[]={"1234567890","!@#$%^&*()","-_=+[]{}\\|~","`;:'\",.<>/?"};
    return symbols ? marks[i] : letters[i];
  }

  char keyAt(int x,int y) const {
    if (unsigned(x)>=128 || y<top || y>=128) return none;
    if (y>=controls) {
      for (int i=0;i<5;++i) if (x<edges[i+1]) return actions[i];
      return none;
    }
    const char* keys=row((y-top)/rowHeight);
    const char k=keys[x*strlen(keys)/128];
    return upper && k>='a' && k<='z' ? k-'a'+'A' : k;
  }

  static void cap(Screen& s,int x,int y,int w,int h,bool solid) {
    if (solid) pixel::fill(s,x+1,y,w-2,h);
    else {
      pixel::fill(s,x+1,y,w-2,1);
      pixel::fill(s,x+1,y+h-1,w-2,1);
    }
    pixel::fill(s,x,y+1,1,h-2);
    pixel::fill(s,x+w-1,y+1,1,h-2);
  }

  void control(Screen& s,int cx,int cy,char k,bool ink) const {
    if (k==deleteKey) {
      for (int j=-4;j<=4;++j) pixel::dot(s,cx-7+(j<0?-j:j),cy+j,ink);
      pixel::fill(s,cx-3,cy-4,10,1,ink);
      pixel::fill(s,cx-3,cy+4,10,1,ink);
      pixel::fill(s,cx+6,cy-3,1,7,ink);
      for (int j=-2;j<=2;++j) {
        pixel::dot(s,cx+1+j,cy+j,ink);
        pixel::dot(s,cx+1-j,cy+j,ink);
      }
      return;
    }
    if (k==shiftKey) {
      const int direction=upper ? -1 : 1;
      for (int j=0;j<4;++j) pixel::fill(s,cx-6-j,cy+(j-4)*direction,2*j+1,1,ink);
      pixel::fill(s,cx-7,upper ? cy-3 : cy,3,4,ink);
      typefont::glyph(s,cx+1,cy-3,upper?'a':'A',1,ink);
      return;
    }
    // Use icons for actions with labels wider than the preview.
    if (cy<top && k==submitKey) {
      typefont::glyph(s,cx-5,cy-7,'>',2,ink);
      return;
    }
    if (cy<top && k==' ') {
      pixel::fill(s,cx-6,cy+1,13,1,ink);
      pixel::fill(s,cx-6,cy-2,1,3,ink);
      pixel::fill(s,cx+6,cy-2,1,3,ink);
      return;
    }
    const char* label=k==pageKey ? (symbols ? (upper?"ABC":"abc") : "#+=") :
                      k==' ' ? "SPACE" : secret ? "JOIN" : "NEXT";
    int x=cx-3*int(strlen(label))+(k!=' ');
    for (;*label;++label,x+=6) typefont::glyph(s,x,cy-3,*label,1,ink);
  }

  void field(Screen& s,char k,bool down,const char* value,const char* error) const {
    const unsigned n=strlen(value), limit=secret ? 63 : 32;
    pixel::text(s,2,2,secret ? "PASSWORD" : "WI-FI NAME");
    char count[12];
    snprintf(count,sizeof count,"%u/%u",n,limit);
    pixel::text(s,100-6*int(strlen(count)),2,count);
    cap(s,0,12,100,13,true);
    const int length=n>15 ? 15 : int(n);
    if (n>15) pixel::text(s,1,15,"<",1,false);
    for (int i=0;i<length;++i) {
      const int x=7+i*6;
      if (secret) pixel::fill(s,x+1,17,3,3,false);
      else typefont::glyph(s,x,15,value[n-length+i],1,false);
    }
    pixel::fill(s,7+6*length,15,1,7,false);

    // Preview the hovered key separately so the sight never hides it.
    cap(s,103,0,25,25,down);
    if (k>' ') typefont::glyph(s,110,5,k,2,!down);
    else if (k) control(s,115,12,k,!down);
    else pixel::text(s,113,9,"-");

    if (error && *error) {
      const unsigned len=strlen(error);
      line(s,len>=20 ? 4 : 64-3*int(len),28,error,20);
    } else if (n>=limit && k!=submitKey) {
      pixel::center(s,28,secret ? "FULL / DEL OR JOIN" : "FULL / DEL OR NEXT");
    } else {
      const char* action=k==submitKey ? (secret ? "JOIN WI-FI" : "NEXT FIELD") :
                         k==deleteKey ? "DELETE" : k==shiftKey ? (upper ? "LOWER CASE" : "UPPER CASE") :
                         k==pageKey ? (symbols ? "LETTERS" : "SYMBOLS") :
                         k==' ' ? "SPACE" : k ? "TYPE" : "AIM BELOW";
      pixel::fill(s,2,29,5,5);
      pixel::text(s,10,28,action);
      pixel::fill(s,88,29,5,5);
      pixel::fill(s,94,29,5,5);
      pixel::text(s,102,28,"BACK");
    }
  }

 public:
  enum class Result { Edit, Submit };

  void reset(bool password) {
    secret=password;
    upper=symbols=false;
  }

  // Supply 33 bytes for a network name and 64 bytes for a passphrase.
  Result press(int x,int y,char* buffer) {
    const char k=keyAt(x,y);
    switch (k) {
      case none: break;
      case shiftKey: upper=!upper; symbols=false; break;
      case pageKey: symbols=!symbols; break;
      case submitKey: return Result::Submit;
      default: {
        const size_t n=strlen(buffer);
        if (k==deleteKey) {
          if (n) buffer[n-1]=0;
        } else if (n<(secret ? 63u : 32u)) {
          buffer[n]=k;
          buffer[n+1]=0;
        }
      }
    }
    return Result::Edit;
  }

  static void line(Screen& s,int x,int y,const char* value,unsigned maxChars) {
    for (unsigned i=0;i<maxChars && value[i];++i,x+=6)
      typefont::glyph(s,x,y,value[i]);
  }

  void draw(Screen& s,int x,int y,bool pressed,const char* buffer,const char* error) const {
    s.clear();
    const char selected=keyAt(x,y);
    field(s,selected,pressed && selected,buffer,error);
    for (int r=0;r<4;++r) {
      const int count=strlen(row(r)), y0=top+r*rowHeight;
      for (int i=0;i<count;++i) {
        const int x0=(128*i+count-1)/count, x1=(128*(i+1)+count-1)/count;
        const char k=keyAt(x0,y0);
        if (i) pixel::dot(s,x0-1,y0-1);
        if (selected==k) cap(s,x0,y0,x1-x0-1,rowHeight-1,!pressed);
        typefont::glyph(s,(x0+x1)/2-3,y0+4,k,1,selected!=k || pressed);
      }
    }
    for (int i=0;i<5;++i) {
      const int x0=edges[i], x1=edges[i+1];
      const bool lit=selected==actions[i] && !pressed;
      cap(s,x0,controls+1,x1-x0-(x1<128),20,lit);
      control(s,(x0+x1)/2,controls+10,actions[i],!lit);
    }
    menu::crosshair(s,x,y,pressed);
  }
};
