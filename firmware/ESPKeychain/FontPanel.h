#pragma once
#include <nvs.h>
#include "MenuArt.h"

// All rendering runs on the UI thread. Only the preference goes to flash.
class FontPanel {
  using Face = pixel::Face;
  bool unsaved=false;

  static Face pick(const menu::Aim& aim) {
    return aim.y<46 ? Face::Gabarito : aim.y<79 ? Face::Gaegu : Face::Pixel;
  }
 public:
  void load() {
    uint8_t value=0;
    nvs_handle_t h;
    auto result=nvs_open("arcade",NVS_READONLY,&h);
    if (result==ESP_OK) {
      result=nvs_get_u8(h,"font",&value);
      nvs_close(h);
    }
    unsaved=(result!=ESP_OK && result!=ESP_ERR_NVS_NOT_FOUND) || value>uint8_t(Face::Pixel);
    pixel::setFace(result==ESP_OK ? Face(value) : Face::Gabarito);
  }

  void apply(const menu::Aim& aim) {
    const auto face=pick(aim);
    if (face==pixel::face() && !unsaved) return;
    pixel::setFace(face);
    unsaved=true;
    nvs_handle_t h;
    if (nvs_open("arcade",NVS_READWRITE,&h)!=ESP_OK) return;
    unsaved=nvs_set_u8(h,"font",uint8_t(face))!=ESP_OK || nvs_commit(h)!=ESP_OK;
    nvs_close(h);
  }

  void draw(menu::Screen& s,const menu::Status& info,const menu::Aim& aim,bool pressed) const {
    using namespace menu;
    bold(s,8,3,unsaved ? "NOT SAVED" : "FONT");
    battery(s,info);
    static constexpr const char* labels[]={"GABARITO","GAEGU","PIXEL"};
    for (int i=0;i<3;++i) {
      const int y=15+33*i;
      const bool hot=pick(aim)==Face(i), ink=!hot || pressed;
      card(s,{1,y,126,30},hot,pressed);
      pixel::drawText(s,8,y+8,labels[i],2,ink,false,Face(i));
      if (Face(i)==pixel::face()) {
        for (int j=0;j<4;++j) fill(s,108+j,y+15+j,2,2,ink);
        for (int j=0;j<9;++j) fill(s,111+j,y+18-j,2,2,ink);
      }
    }
    gridFooter(s,unsaved ? "RETRY SAVE" : pick(aim)==pixel::face() ? "IN USE" : "APPLY");
    crosshair(s,bound(aim.x,8,119),bound(aim.y,22,103),pressed,7);
  }
};
