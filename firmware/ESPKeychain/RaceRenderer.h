#pragma once
#include "Pixel.h"
#include "RacePhysics.h"
#include "RaceModels.h"
#include <stdlib.h>

namespace race {
// A small software rasterizer. Both ink colours write depth so e.g. the
// dark side of a car masks a white kerb, regardless of drawing order.
class Renderer {
  using Screen=keychain::Screen;
  // View coordinates are metres right, down and forward from the eye.
  // After projection, Point holds a pixel column, a row and a depth
  // score. A larger score means the surface is closer.
  struct View {
    float x,y,z;
    View operator+(View b) const { return {x+b.x,y+b.y,z+b.z}; }
    View operator-(View b) const { return {x-b.x,y-b.y,z-b.z}; }
    View operator*(float k) const { return {x*k,y*k,z*k}; }
  };
  struct Point { int x,y,z; };
  static constexpr int top=22, horizon=54, focal=91;
  static constexpr float nearPlane=2;
  uint16_t depth[128-top][128];
  Screen* screen;
  Vec eye,forward;
  float elevation,cp,sp,cb,sb;

  // Apply yaw, pitch and bank in world space, before perspective division.
  View basis(Vec p,float height) const {
    const float along=p.dot(forward),across=p.dot(forward.right());
    const float down=along*sp-height*cp;
    return {across*cb+down*sb,down*cb-across*sb,along*cp+height*sp};
  }
  // A position needs both translation and rotation. A direction like
  // the car's right axis only needs basis(), since moving the eye
  // cannot change which way the car faces.
  View camera(Vec p,float height) const { return basis(p-eye,height-elevation); }
  Point project(View v) const {
    // Double the distance and a car spans half as many pixels. We also
    // save a scaled 1/z because it changes linearly across a flat face
    // on screen. That makes depth testing cheap between its corners.
    const float inv=1/v.z;
    return {int(64.5f-49*sb+v.x*(focal*inv)),int(horizon+.5f+v.y*(focal*inv)),int(64000*inv)};
  }
  static View clip(View a,View b) {
    // Interpolate the point where this edge crosses the near plane.
    // Cutting the edge before dividing by z keeps a road panel that
    // extends behind the eye from flipping over the whole screen.
    const float t=(nearPlane-a.z)/(b.z-a.z);
    return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,nearPlane};
  }
  void put(int x,int y,int z,bool ink) {
    // The top rows belong to the instruments. Indexing from top saves
    // their depth storage. Zero means nothing has drawn here yet.
    auto& old=depth[y-top][x];
    if(z<old)return;
    old=uint16_t(z);
    pixel::dot(*screen,x,y,ink);
  }
  // Scanline interpolation of reciprocal depth, with eight fractional
  // bits for the inner loop. Keep offscreen work bounded near the camera.
  void triangle(Point a,Point b,Point c,bool ink,int bias) {
    // Sort the corners from top to bottom. Each row crosses the long
    // edge a-c and one short edge. At b the short edge switches from
    // a-b to b-c. Fill the pixels between those two crossings.
    if(a.y>b.y) { const Point t=a;a=b;b=t; }
    if(b.y>c.y) { const Point t=b;b=c;c=t; }
    if(a.y>b.y) { const Point t=a;a=b;b=t; }
    if(c.y<top || a.y>=128 || a.y==c.y ||
       (a.x<0 && b.x<0 && c.x<0) || (a.x>=128 && b.x>=128 && c.x>=128))return;
    auto edge=[](Point p,Point q,int y) {
      if(p.y==q.y)return p;
      const int t=(y-p.y)*16384/(q.y-p.y);
      return Point{p.x+(((q.x-p.x)*t+8192)>>14),y,p.z+(((q.z-p.z)*t)>>14)};
    };
    const int end=c.y<127?c.y:127;
    for(int y=a.y>top?a.y:top;y<=end;++y) {
      Point l=edge(a,c,y),r=y<b.y?edge(a,b,y):edge(b,c,y);
      if(l.x>r.x) { const Point t=l;l=r;r=t; }
      if(l.x>=128 || r.x<0) continue;
      const int dz=r.x==l.x?0:(r.z-l.z)*256/(r.x-l.x);
      int z=(l.z+bias)*256;
      if(l.x<0) { z-=l.x*dz; l.x=0; }
      if(r.x>127) r.x=127;
      for(int x=l.x;x<=r.x;++x,z+=dz)put(x,y,z>>8,ink);
    }
  }
  // Clip a convex face against the near plane, then triangulate the fan.
  void face(const View* v,int count,bool ink,int bias=0) {
    Point p[6];
    int n=0;
    for(int i=0,prev=count-1;i<count;prev=i++) {
      const bool inside=v[i].z>=nearPlane;
      if(inside!=(v[prev].z>=nearPlane))p[n++]=project(clip(v[prev],v[i]));
      if(inside)p[n++]=project(v[i]);
    }
    for(int i=2;i<n;++i)triangle(p[0],p[i-1],p[i],ink,bias);
  }
  void panel(View a,View b,View c,View d,bool ink,int bias=0) {
    const View v[]={a,b,c,d};
    face(v,4,ink,bias);
  }
  void line(View a,View b,bool ink,int bias=35) {
    if(a.z<nearPlane && b.z<nearPlane)return;
    if(a.z<nearPlane)a=clip(a,b);
    if(b.z<nearPlane)b=clip(b,a);
    stroke(project(a),project(b),ink,bias);
  }
  void stroke(Point p,Point q,bool ink,int bias) {
    const int dx=abs(q.x-p.x),dy=abs(q.y-p.y);
    const int n=dx>dy?dx:dy;
    if((p.x<0 && q.x<0)||(p.x>127 && q.x>127)||
       (p.y<top && q.y<top)||(p.y>127 && q.y>127))return;
    for(int i=0;i<=n;++i) {
      const int t=n?i*16384/n:0;
      const int x=p.x+(((q.x-p.x)*t+8192)>>14),y=p.y+(((q.y-p.y)*t+8192)>>14);
      if(unsigned(x)<128 && y>=top && y<128)put(x,y,p.z+bias+(((q.z-p.z)*t)>>14),ink);
    }
  }

  // Mesh vertices use millimetres. Convert just the pose to fixed point
  // (12 fractional bits), then project in half-millimetres. The frustum
  // limits admitted models to 80 m sideways, keeping products in int32.
  struct Row {
    int offset,x,y,z;
    Row(float o,float a,float b,float c)
      : offset(int(o*4096000)),x(int(a*4096)),y(int(b*4096)),z(int(c*4096)) {}
    int apply(Model::Local p) const { return (offset+x*p.x+y*p.y+z*p.z)>>11; }
  };
  Point projected[Model::capacity];
  void model(const Model& mesh,View origin,View right,View up,View front) {
    // The three rows turn a model vertex into a camera position.
    // Each combines the model's origin with its right, up and forward
    // axes. Cache the resulting pixel once for every face that uses it.
    const Row across(origin.x,right.x,up.x,front.x);
    const Row down(origin.y,right.y,up.y,front.y);
    const Row along(origin.z,right.z,up.z,front.z);
    // For this integer projection, 1 metre is 2000 half-millimetres.
    // Multiplying the usual 64000 by 2000 gives the same depth score
    // as project(), so cars and road markings can hide one another.
    const int center=int((64.5f-49*sb)*64);
    for(int i=0;i<mesh.points;++i) {
      const auto v=mesh.vertices[i];
      const int z=along.apply(v);
      // Only the road crosses the near plane. Cull whole objects if the
      // camera gets inside one, so walls never obscure the player's car.
      if(z<int(2000*nearPlane))return;
      projected[i]={(center+across.apply(v)*(focal*64)/z)>>6,
                    ((horizon*64+32)+down.apply(v)*(focal*64)/z)>>6,128000000/z};
    }
    for(int i=0;i<mesh.count;++i) {
      const auto face=mesh.faces[i];
      const Point a=projected[face.a],b=projected[face.b],c=projected[face.c];
      if(face.b==face.c)stroke(a,b,face.ink,65);
      else {
        triangle(a,b,c,face.ink,0);
        if(face.c!=face.d)triangle(a,c,projected[face.d],face.ink,0);
      }
    }
  }
  void vehicle(const Car& car,const Track& track,bool player) {
    View pos=camera(car.position,car.road.height);
    if(!player && (car.finished || pos.z<6.8f || pos.z>75 || fabsf(pos.x)>.8f*pos.z+3))return;
    const float slope=car.road.grade*car.heading.dot(track.at(car.road.index).forward);
    const float inv=1/sqrtf(1+slope*slope);
    // Align the forward and up axes with the slope. Then rotate the
    // up and right axes around the nose by the simulated roll angle.
    // The mesh stays the same through a turn or even a rollover.
    const View f=basis(car.heading*inv,slope*inv);
    const View u=basis(car.heading*(-slope*inv),inv);
    const View r=basis(car.heading.right(),0);
    const float co=cosf(car.roll),si=sinf(car.roll);
    const View up=u*co-r*si;
    // A dark contact patch keeps the silhouette visible over white lines.
    const View span=r*1.19f, rear=pos-f*1.88f, nose=pos+f*1.72f;
    panel(rear-span,rear+span,nose+span,nose-span,false,135);
    model(vehicles[player][car.braking],pos+u*car.height-up*Car::cg-f*1.17f,
          r*co+u*si,up,f);
  }

  void debris(const Particles& particles) {
    particles.draw([&](float x,float y,float z,float dx,float dy,float dz,Kind kind,float life) {
      const View v=camera({x,z},y);
      if(v.z<3 || v.z>42 || fabsf(v.x)>v.z)return;
      const Point p=project(v);
      if(unsigned(p.x)>=128 || p.y<top || p.y>=128)return;
      if(kind==Kind::Spark) {
        line(v,v+basis({dx,dz},dy),true);
        if(life>.6f && p.y>top)put(p.x,p.y-1,p.z,true);
        return;
      }
      // Sparse white flecks leave the road legible. Smoke spreads into
      // hollow puffs as it rises, grit stays solid and falls back down.
      if(kind==Kind::Smoke && v.z<16 && life>.2f) {
        const int width=life>.6f?1:2;
        if(p.x>=width)put(p.x-width,p.y,p.z,true);
        if(p.x+width<128)put(p.x+width,p.y,p.z,true);
        if(p.y>top)put(p.x,p.y-1,p.z,true);
      } else {
        put(p.x,p.y,p.z,true);
        if(life>.65f && v.z<12 && p.x<127)put(p.x+1,p.y,p.z,true);
      }
    });
  }

  void backdrop(unsigned course) {
    // The distant skyline wraps once around the compass. Nearby scenery
    // uses full perspective while this layer only rotates with the camera.
    const int yaw=int(atan2f(forward.z,forward.x)*(512/6.2831853f));
    const int band=horizon+int(sp*focal);
    static constexpr int hills[]={7,16,4,10,21,8,12,5,18,6,3,13,9,20,8,11};
    int last=0;
    for(int x=0;x<128;++x) {
      const int u=(x+yaw+512)&511,i=u/16;
      const int h=hills[i&15], next=hills[(i+1)&15];
      const int base=band-int((x-64)*sb);
      int roof=base-h-(next-h)*(u%16)/16;
      if(course==1)roof=base-3-hills[(u/8)&15]/2;
      if(course==2)roof=base-3-(u%32<19?h*2/3:0);
      if(!x)last=roof;
      for(int y=last;y!=roof;y+=y<roof?1:-1)screen->plot(x,y);
      screen->plot(x,roof);
      if(course==1 && !(x%3))
        for(int y=roof+3;y<base-1;y+=3)screen->plot(x,y);
      if(course==0 && roof<base-11 && (u&2))screen->plot(x,roof+2);
      screen->plot(x,base);
      last=roof;
    }
  }
  struct Section {
    View center,right;
    View at(float offset) const { return center+right*offset; }
  };
  Section section(const Station& p) const {
    return {camera(p.center,p.height),basis(p.forward.right(),0)};
  }
  // Two uprights beyond the guard rails, with knee braces and a chequered
  // gantry. Keep its underside above the chase camera through the crossing.
  void gantry(const Section& base,View up) {
    constexpr float span=rail+1, tile=span/9;
    const View low=up*6.55f, high=low+up*(2*tile);
    for(int side:{-1,1}) {
      const View p=base.at(rail*side),q=base.at(span*side);
      panel(p,q,q+low,p+low,true);
      const View brace[]={p+low,p+low-up*2,base.at((rail-2)*side)+low};
      face(brace,3,true);
      for(int i=1;i<6;i+=2)panel(p+up*i,q+up*i,q+up*(i+.5f),p+up*(i+.5f),false,20);
    }
    panel(base.at(-span)+low,base.at(span)+low,base.at(span)+high,base.at(-span)+high,false);
    for(int i=0;i<18;++i) {
      const View p=base.at((i-9)*tile)+low+up*((i&1)*tile);
      const View q=p+base.right*tile;
      panel(p,q,q+up*tile,p+up*tile,true,25);
    }
    line(base.at(-span)+low,base.at(span)+low,true);
    line(base.at(-span)+high,base.at(span)+high,true);
  }
  void road(const Track& track,int index) {
    const View up=basis({},1);
    // Imagine a strip of ribbon. Each section spans the track from
    // left to right. Join consecutive sections to make the road, then
    // reuse those same offsets to place kerbs and rails on its edges.
    Section a=section(track.at(index-23));
    for(int n=index-23;n<index+23;++n) {
      const Section b=section(track.at(n+1));
      const Section start=a;
      a=b;
      if(start.center.z< -6 || start.center.z>90 ||
         fabsf(start.center.x)>.85f*start.center.z+17)continue;
      const int j=(n+Track::count)%Track::count;
      // Draw the dark road first. A small positive depth bias on the
      // painted lines keeps rounding from burying them in the asphalt.
      panel(start.at(-rail),start.at(rail),b.at(rail),b.at(-rail),false);
      if(j%2==0)line(start.center,b.center,true,80);
      if(j==0) {
        gantry(start,up);
        const View step=(b.center-start.center)*.16f;
        for(int k=-8;k<8;++k) {
          const View p=start.at(k*.7f)+step*float(k&1);
          const View q=p+start.right*.7f;
          panel(p,q,q+step,p+step,true,110);
        }
      }
      for(int side=-1;side<=1;side+=2) {
        const float sign=float(side);
        const View edge=start.at(asphalt*sign),end=b.at(asphalt*sign);
        line(edge,end,true,90);
        if(j%2)panel(edge,start.at(6.1f*sign),b.at(6.1f*sign),end,true,85);
        const View post=start.at(rail*sign);
        // Stationary grit marks the loose shoulder. A moving plume can
        // then be distinguished from the edge of the asphalt.
        if(post.z>4 && post.z<32 && fabsf(post.x)<post.z) {
          for(int k=0;k<5;++k) {
            const float t=((j*11+k*7)%23)*.04f;
            const float offset=sign*(6.4f+((j*7+k*5)%13)*.26f);
            const View grit=start.at(offset)*(1-t)+b.at(offset)*t;
            if(grit.z<nearPlane)continue;
            const Point p=project(grit);
            if(unsigned(p.x)<128 && p.y>=top && p.y<128)put(p.x,p.y,p.z+85,true);
          }
        }
        line(post,post+up*1.15f,true);
        line(post+up*.88f,b.at(rail*sign)+up*.88f,true);
        // A warning board on the outside of each sharp bend.
        const auto& p=track.at(n);
        if(j%3==0 && p.forward.right().dot(track.at(n+4).forward)*sign<-.38f) {
          const View tip=post+up*2.2f;
          const View back=tip+start.right*(1.2f*sign);
          line(tip,back+up,true);
          line(tip,back-up,true);
          line(post,tip,true);
        }
        if((j+(side==1?3:0))%6)continue;
        const View base=start.at(sign*(rail+4));
        if(base.z<8 || base.z>75 || fabsf(base.x)>.8f*base.z+3)continue;
        model(scenery[track.id][(j/3)%3==1],base,start.right,up,basis(p.forward,0));
      }
    }
  }
 public:
  void draw(Screen& s,const Heat& heat) {
    screen=&s;
    memset(depth,0,sizeof depth);
    const Car& c=heat.cars[0];
    const Track& track=heat.track;
    const int n=c.road.index;
    // Follow the direction of motion partway so the tail visibly steps
    // out when the car slides. Bank from tyre forces, not the tilt input.
    const float lean=clamp(c.cornering/26,-1,1);
    const float slide=clamp(c.sideways()/fmaxf(9,fabsf(c.speed())),-.62f,.62f);
    forward=(c.heading+c.heading.right()*(slide*.8f-lean*.09f)).unit();
    eye=c.position-forward*10.8f;
    const Station& a=track.at(n-2);
    const Station& b=track.at(n+2);
    const float slope=(b.height-a.height)/(b.center-a.center).length()*forward.dot(track.at(n).forward);
    elevation=c.road.height+5.6f-10.8f*slope;
    cp=1/sqrtf(1+slope*slope);
    sp=slope*cp;
    sb=lean*.155f;
    cb=sqrtf(1-sb*sb);
    backdrop(track.id);
    road(track,n);
    for(int i=3;i>=0;--i)vehicle(heat.cars[i],track,i==0);
    debris(heat.effects);
  }
};
} // namespace race
