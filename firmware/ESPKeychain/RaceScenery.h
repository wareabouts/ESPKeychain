#pragma once

namespace raceScenery {

// Local metres. The base is at ground level and the roof faces +Y.
// Keep the broad faces bright so each silhouette reads from a distance.
template<class Mesh>
constexpr void block(Mesh& m,float x,float bottom,float top,float w,float d,float taper=1) {
  const float l=x-w,r=x+w,a=x-w*taper,b=x+w*taper,h=d*taper;
  m.quad({l,bottom,-d},{r,bottom,-d},{b,top,-h},{a,top,-h},true);
  m.quad({r,bottom,d},{l,bottom,d},{a,top,h},{b,top,h},true);
  m.quad({l,bottom,d},{l,bottom,-d},{a,top,-h},{a,top,h},true);
  m.quad({r,bottom,-d},{r,bottom,d},{b,top,h},{b,top,-h},true);
  m.quad({a,top,-h},{b,top,-h},{b,top,h},{a,top,h},true);
}

template<class Mesh>
constexpr void peak(Mesh& m,float y,float top,float w) {
  m.tri({-w,y,-w},{w,y,-w},{0,top,0},true);
  m.tri({w,y,w},{-w,y,w},{0,top,0},true);
  m.tri({-w,y,w},{-w,y,-w},{0,top,0},true);
  m.tri({w,y,-w},{w,y,w},{0,top,0},true);
}

template<class Mesh>
constexpr void prop(Mesh& m,unsigned course,int variant) {
  if(course==0 && !variant) { // Alpine pine
    block(m,0,0,1.6f,.36f,.36f);
    peak(m,1.4f,5.6f,2);
    peak(m,3.7f,7,1.55f);
  } else if(course==0) { // Chalet with a pitched roof and a chimney
    block(m,0,0,2.9f,2.2f,1.4f);
    block(m,1.3f,3,5.9f,.42f,.42f);
    for(int side=-1;side<=1;side+=2) {
      const float x=2.4f*side,z=1.6f*side;
      m.quad({x,2.9f,-1.6f},{x,2.9f,1.6f},{0,5.2f,1.6f},{0,5.2f,-1.6f},true);
      m.tri({-2.4f,2.9f,z},{2.4f,2.9f,z},{0,5.2f,z},true);
      m.line({-2.4f,2.9f,z},{2.4f,2.9f,z},false);
    }
    m.quad({-.6f,0,-1.42f},{.6f,0,-1.42f},{.6f,2,-1.42f},{-.6f,2,-1.42f},false);
  } else if(course==1 && !variant) { // Lighthouse and lantern room
    block(m,0,0,4.6f,1.65f,1.65f,.56f);
    block(m,0,4.6f,5.65f,.64f,.64f);
    peak(m,5.65f,6.85f,1.38f);
    for(int side=-1;side<=1;side+=2) {
      const float r=1.34f*side;
      m.line({-1.34f,2,r},{1.34f,2,r},false);
      m.line({r,2,-1.34f},{r,2,1.34f},false);
    }
  } else if(course==1) { // Two offset freight containers
    for(int i=0;i<2;++i) {
      const float x=i ? .35f : -.35f,y=i*2.3f;
      block(m,x,y,y+2.3f,2.2f,1.35f);
      for(int j=-1;j<=1;++j)
        m.line({x+j,y+.4f,-1.35f},{x+j,y+1.9f,-1.35f},false);
    }
    m.line({-2.55f,2.3f,-1.35f},{2.55f,2.3f,-1.35f},false);
  } else if(!variant) { // Saguaro with staggered arms
    auto stem=[&](float x,float base,float top,float r) {
      m.quad({x-r,base,-r},{x+r,base,-r},{x+r,top,-r},{x-r,top,-r},true);
      m.quad({x+r,base,-r},{x,base,r},{x,top,r},{x+r,top,-r},true);
      m.quad({x,base,r},{x-r,base,-r},{x-r,top,-r},{x,top,r},true);
      m.tri({x-r,top,-r},{x+r,top,-r},{x,top,r},true);
    };
    stem(0,0,6.4f,.52f);
    for(int side=-1;side<=1;side+=2) {
      const float x=side*1.8f,y=side<0?1.9f:3;
      stem(x,y,y+2.55f,.44f);
      m.quad({0,y+.2f,0},{x,y,0},{x,y+.85f,0},{0,y+1.05f,0},true);
    }
  } else { // Sandstone towers and an overhanging cap
    block(m,-.75f,0,5.8f,1.6f,1.75f,.58f);
    block(m,-.75f,5.8f,6.7f,1.27f,1.18f);
    block(m,1.25f,0,3.75f,1.3f,1.4f,.51f);
    m.line({-2,5.8f,-1.18f},{.5f,5.8f,-1.18f},false);
  }
}

} // namespace raceScenery
