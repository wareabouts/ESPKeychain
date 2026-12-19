#pragma once
#include "Keychain.h"
#include <math.h>

// Map gravity into a local frame whose normal is the resting gravity vector.
// Projection, unlike subtracting a Y offset, still works at a vertical screen.
struct PlayAngle {
  struct Vector {
    float x=0,y=0,z=0;
    Vector() = default;
    explicit Vector(const keychain::Frame& f):x(f.gravityX),y(f.gravityY),z(f.accelZ) {}
    float dot(Vector v) const { return x*v.x+y*v.y+z*v.z; }
  };
  Vector right,down;
  bool ready=false;
  float rollCos=1,rollSin=0,radius=0,normal=0;

  bool set(Vector v) {
    const float norm=sqrtf(v.dot(v));
    if (norm<.2f) return false;
    const float x=v.x/norm, y=v.y/norm, z=v.z/norm;
    const float yz=sqrtf(y*y+z*z);
    if (yz>.06f) {
      right.x=yz; right.y=-x*y/yz; right.z=-x*z/yz;
      down.x=0; down.y=z/yz; down.z=-y/yz;
    } else {
      // Side edge down. Project the display Y axis instead.
      const float xz=sqrtf(x*x+z*z);
      right.x=z/xz; right.y=0; right.z=-x/xz;
      down.x=-x*y/xz; down.y=xz; down.z=-z*y/xz;
    }
    // In Racing, twisting an upright screen moves gravity between X and Y.
    // Keep the steering angle and radial pitch independent of one another.
    radius=fabsf(y)>.45f ? copysignf(sqrtf(x*x+y*y),y) : 0;
    if (radius) {
      rollCos=y/radius;
      rollSin=x/radius;
      normal=z;
    }
    ready=true;
    return true;
  }
  void apply(keychain::Frame& f,bool wheel=false) const {
    if (!ready) return;
    const Vector v(f);
    if (wheel && radius) {
      f.gravityX=v.x*rollCos-v.y*rollSin;
      const float distance=copysignf(sqrtf(v.x*v.x+v.y*v.y),radius);
      f.gravityY=distance*normal-v.z*radius;
    } else {
      f.gravityX=right.dot(v);
      f.gravityY=down.dot(v);
    }
    f.relativeTilt=true;
  }
};

// The tilt used to reach a corner tile rarely matches a comfortable grip.
// Give the player time to move, then average a short still interval.
struct Centering {
  using Vector=PlayAngle::Vector;
  uint32_t entered=0, since=0;
  Vector rest;
  unsigned samples=0;
  int progress=-1;
  void begin(uint32_t now) {
    entered=now;
    samples=0;
    progress=-1;
  }
  bool sample(const keychain::Frame& f,PlayAngle& angle) {
    const Vector v(f);
    if (f.nowMs-entered<480) return false;
    const float norm2=v.dot(v);
    const float dx=v.x-rest.x,dy=v.y-rest.y,dz=v.z-rest.z;
    if (!samples || norm2<.55f || norm2>1.5f || dx*dx+dy*dy+dz*dz>.0064f) {
      since=f.nowMs;
      rest=v;
      samples=1;
      return false;
    }
    ++samples;
    rest.x+=dx/samples; rest.y+=dy/samples; rest.z+=dz/samples;
    return f.nowMs-since>=320 && angle.set(rest);
  }
};
