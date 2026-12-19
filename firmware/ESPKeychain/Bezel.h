#pragma once

// The 3 mm radius on a 1.5-inch square OLED is about 14.25 pixels.
// Keep a 15 px radius. Row insets are rounded out to whole pixels.
namespace bezel {
inline int inset(int y) {
  static constexpr unsigned char arc[]={15,10,8,6,5,4,3,3,2,2,1,1,1,1,1};
  const int d=y<64 ? y : 127-y;
  return d<0 ? 15 : d<15 ? arc[d] : 0;
}

// Project a fixed-point position back into the opening. Limit both axes
// together so a diagonal push slides along the arc without a sideways jump.
inline void keepInside(int& x,int& y,int unit,int margin) {
  const int edge=127*unit;
  const int dx=x<64*unit ? x : edge-x, dy=y<64*unit ? y : edge-y;
  if (dx>=(15+margin)*unit || dy>=(15+margin)*unit) return;
  int left=dx/unit-margin, top=dy/unit-margin;
  while (left<inset(top)) {
    if (left<top) ++left;
    else ++top;
  }
  const int limitX=(left+margin)*unit, limitY=(top+margin)*unit;
  if (dx<limitX) x=x<64*unit ? limitX : edge-limitX;
  if (dy<limitY) y=y<64*unit ? limitY : edge-limitY;
}
} // namespace bezel
