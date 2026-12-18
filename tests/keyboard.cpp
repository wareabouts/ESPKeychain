#include "Keyboard.h"
#include <cassert>
#include <cstdio>
#include <set>
#include <string>

using Result = Keyboard::Result;
using Screen = keychain::Screen;

static bool equal(const Screen& a,const Screen& b) {
  return !memcmp(a.pixels,b.pixels,sizeof a.pixels);
}

static void checkGlyphs() {
  std::set<std::string> glyphs;
  for (char c=' ';c<='~';++c) {
    Screen s;
    const char str[]={c,'X',0};
    Keyboard::line(s,0,0,str,1);
    assert(!s.pixels[5] && !s.pixels[6]);
    assert(glyphs.emplace(reinterpret_cast<char*>(s.pixels),5).second);
  }
  assert(glyphs.size()==95);
}

static void checkLayout() {
  static const char* rows[][4]={
    {"1234567890","qwertyuiop","asdfghjkl-","zxcvbnm._@"},
    {"1234567890","QWERTYUIOP","ASDFGHJKL-","ZXCVBNM._@"},
    {"1234567890","!@#$%^&*()","-_=+[]{}\\|~","`;:'\",.<>/?"}
  };
  Keyboard k;
  std::set<char> typed;
  char buffer[33]={};
  for (int p=0;p<3;++p) {
    const auto& page=rows[p];
    if (p==1) k.press(15,116,buffer);
    if (p==2) k.press(41,116,buffer);
    for (int r=0;r<4;++r) for (int x=0;x<128;++x) {
      const char expected=page[r][x*strlen(page[r])/128];
      for (int y : {38+17*r,54+17*r}) {
        assert(k.press(x,y,buffer)==Result::Edit);
        assert(buffer[0]==expected && !buffer[1]);
        typed.insert(buffer[0]);
        assert(k.press(94,116,buffer)==Result::Edit && !*buffer);
      }
      // The large preview must match the key under the sight.
      Screen preview,glyph;
      k.draw(preview,x,46+17*r,false,buffer,nullptr);
      typefont::glyph(glyph,110,5,expected,2);
      for (int j=5;j<=18;++j) for (int i=110;i<=119;++i) {
        const int offset=i+128*(j/8);
        assert(!((preview.pixels[offset]^glyph.pixels[offset]) & (1<<(j%8))));
      }
    }
  }
  k.press(68,106,buffer);
  typed.insert(buffer[0]);
  assert(typed.size()==95 && *typed.begin()==' ' && *typed.rbegin()=='~');
  k.press(26,106,buffer); // Return to letters, preserving shift.
  k.press(5,63,buffer);
  k.press(0,127,buffer);
  k.press(5,63,buffer);
  assert(!strcmp(buffer," Qq"));
  assert(k.press(115,116,buffer)==Result::Submit);
  assert(k.press(127,127,buffer)==Result::Submit);
  assert(k.press(101,106,buffer)==Result::Submit);
  assert(k.press(12,37,buffer)==Result::Edit);
  assert(k.press(-1,88,buffer)==Result::Edit);
  assert(k.press(128,90,buffer)==Result::Edit);
  assert(!strcmp(buffer," Qq"));
}

static void checkFields(bool password) {
  Keyboard k;
  char field[65]={};
  const unsigned max=password ? 63 : 32;
  field[max+1]='!';
  k.press(15,116,field);
  k.reset(password);
  k.press(94,116,field);
  assert(!*field);
  for (unsigned i=0;i<=max;++i) k.press(6,63,field);
  assert(*field=='q' && strlen(field)==max && field[max+1]=='!');
  k.press(83,127,field);
  assert(strlen(field)==max-1 && field[max+1]=='!');
  k.press(68,116,field);
  assert(field[max-1]==' ' && !field[max]);
  assert(k.press(115,116,field)==Result::Submit);
  assert(strlen(field)==max);

  Screen initial,changed;
  k.draw(initial,6,63,false,field,"");
  field[0]='D'; // Outside the visible window.
  k.draw(changed,6,63,false,field,nullptr);
  assert(equal(initial,changed));
  memset(field,'A',max);
  k.draw(changed,6,63,false,field,nullptr);
  assert(equal(initial,changed)==password);
  initial=changed;
  k.draw(changed,6,63,true,field,nullptr);
  assert(!equal(initial,changed));
  k.draw(changed,6,63,false,field,"CHECK YOUR ENTRY");
  assert(!equal(initial,changed));
  k.press(100,106,field);
  k.draw(changed,6,63,false,field,nullptr);
  assert(!equal(initial,changed));
}

int main() {
  checkGlyphs();
  checkLayout();
  checkFields(false);
  checkFields(true);
  puts("Keyboard passed: 95 ASCII keys, target boundaries, previews, case, field limits and masking");
}
