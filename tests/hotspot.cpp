#include "Hotspot.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#ifdef __OBJC__
#import <CoreImage/CoreImage.h>
#import <Foundation/Foundation.h>
#endif

// Hotspot.cpp uses synthetic credentials and no device APIs in native builds.
namespace {
bool lit(const keychain::Screen& screen, int x, int y) {
  return (screen.pixels[(y/8)*128+x] >> (y%8)) & 1;
}

void checkPixels(const keychain::Screen& screen) {
  assert(screen.panelOn && screen.dirty);
  for (int y=2; y<113; ++y) {
    for (int x=8; x<119; ++x) {
      if (x<20 || y<14 || x>=107 || y>=101) assert(lit(screen,x,y));
      else assert(lit(screen,x,y) == lit(screen,x-(x-20)%3,y-(y-14)%3));
    }
  }
  assert(!lit(screen,20,14) && !lit(screen,106,14));
  assert(!lit(screen,20,100) && lit(screen,23,17));
}

#ifdef __OBJC__
// Optional macOS independent decode. Build as Objective-C++ with -fobjc-arc
// -framework CoreImage -framework Foundation. All frames stay in RAM.
void scan(const keychain::Screen& screen) {
  @autoreleasepool {
    static CIContext* context = [CIContext contextWithOptions:@{kCIContextUseSoftwareRenderer:@YES}];
    static CIDetector* detector = [CIDetector detectorOfType:CIDetectorTypeQRCode
        context:context options:@{CIDetectorAccuracy:CIDetectorAccuracyHigh}];
    assert(detector);
    uint8_t pixels[128*128];
    for (int y=0; y<128; ++y)
      for (int x=0; x<128; ++x) pixels[y*128+x] = lit(screen,x,y) ? 255 : 0;
    NSData* data = [NSData dataWithBytes:pixels length:sizeof pixels];
    CIImage* image = [CIImage imageWithBitmapData:data bytesPerRow:128
      size:CGSizeMake(128,128) format:kCIFormatL8 colorSpace:nil];
    NSArray* hits = [detector featuresInImage:image];
    assert(hits.count==1);
    CIQRCodeFeature* qr = hits.firstObject;
    NSString* expected = [NSString stringWithFormat:@"WIFI:T:WPA;S:%s;P:%s;;",
                          hotspot::ssid(), hotspot::password()];
    assert([qr.messageString isEqualToString:expected]);
  }
}
#endif
}  // namespace

int main() {
  keychain::Screen screen;
  const char* pass = hotspot::password();
  char previous[17] = {};
  assert(!hotspot::active() && hotspot::clients()==0);
  assert(!*pass && !*hotspot::ssid() && !*hotspot::ip());
  assert(hotspot::stop());

  // Validate the station before powering the radio. These strings are
  // synthetic and never passed to networking APIs in the host tests.
  const char* network = "12345678901234567890123456789012";
  const char* key = "123456789012345678901234567890123456789012345678901234567890123";
  assert(hotspot::join("",key));
  assert(hotspot::join("123456789012345678901234567890123",key));
  assert(hotspot::join(network,""));
  assert(hotspot::join(network,"1234567"));
  assert(hotspot::join(network,"01234567\n"));
  assert(hotspot::join(network,"1234567890123456789012345678901234567890123456789012345678901234"));
  assert(!hotspot::active() && !*hotspot::ssid());
  assert(!hotspot::join(network,key));
  const char* selected=hotspot::ssid();
  assert(!strcmp(selected,network) && !*hotspot::password());
  assert(!hotspot::start() && hotspot::active() && !*hotspot::ip());
  assert(hotspot::link()==hotspot::Link::Online && *hotspot::ip());
  hotspot::draw(screen); // An existing station link must never become a QR.
  assert(!lit(screen,8,2));
  assert(hotspot::stop() && !*selected && !*hotspot::ip());
  assert(hotspot::link()==hotspot::Link::Failed);
  assert(!hotspot::join(" Guest 2.4 GHz! ","Aa #$;!0"));
  assert(!strcmp(hotspot::ssid()," Guest 2.4 GHz! ") && !*hotspot::password());
  assert(hotspot::stop());

  for (int i=0; i<64; ++i) {
    assert(hotspot::start() && hotspot::active());
    assert(hotspot::join(network,key) && hotspot::link()==hotspot::Link::Failed);
    assert(std::strlen(hotspot::ssid())==8);
    assert(!std::strncmp(hotspot::ssid(),"KEY-",4));
    assert(std::strlen(pass)==16 && std::strcmp(previous,pass));
    constexpr char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    assert(std::strspn(pass,alphabet)==16);
    assert(std::strspn(hotspot::ssid()+4,alphabet)==4);
    assert(*hotspot::ip() && hotspot::clients()==0);
    std::strcpy(previous,pass);
    screen.panelOn = screen.dirty = false;
    hotspot::draw(screen);
    checkPixels(screen);
#ifdef __OBJC__
    scan(screen);
#endif
    const auto initial = screen;
    assert(hotspot::start() && !std::strcmp(previous,pass));
    hotspot::draw(screen);
    assert(!std::memcmp(screen.pixels,initial.pixels,sizeof screen.pixels));

    assert(hotspot::stop() && !hotspot::active());
    assert(!*pass && !*hotspot::ssid() && !*hotspot::ip());
    hotspot::draw(screen);
    assert(!lit(screen,8,2) && !lit(screen,118,112));
    assert(hotspot::stop());
  }
#ifdef __OBJC__
  std::puts("Core Image decoded all 64 Wi-Fi payloads");
#endif
  std::puts("Hotspot lifecycle, synthetic credentials and QR raster OK");
}
