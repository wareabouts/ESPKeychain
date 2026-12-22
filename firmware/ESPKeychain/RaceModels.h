#pragma once
#include "RaceCar.h"
#include "RaceScenery.h"
#include "RaceTracks.h"
#include <stdint.h>

namespace race {
// Index the meshes at compile time. The C6 can then transform and project
// each shared vertex only once, with no heap allocation in the draw loop.
struct Model {
  using Vertex=raceCar::Vertex;
  struct Local { int16_t x,y,z; }; // millimetres
  struct Face { uint8_t a,b,c,d; bool ink; };
  static constexpr unsigned capacity=96;
  Local vertices[capacity]{};
  Face faces[64]{};
  uint8_t points=0, count=0;

  constexpr static int16_t mm(float v) { return int16_t(v*1000+(v>=0?.5f:-.5f)); }
  // Two neighbouring panels often name the same corner. Round to
  // millimetres before looking it up so tiny differences in floating
  // point calculations still give them the same vertex number.
  constexpr uint8_t index(Vertex v) {
    const Local p{mm(v.x),mm(v.y),mm(v.z)};
    for(uint8_t i=0;i<points;++i) {
      const Local q=vertices[i];
      if(p.x==q.x && p.y==q.y && p.z==q.z)return i;
    }
    vertices[points]=p;
    return points++;
  }
  // Repeat the last index for a triangle or a line.
  constexpr void quad(Vertex a,Vertex b,Vertex c,Vertex d,bool ink) {
    faces[count++]={index(a),index(b),index(c),index(d),ink};
  }
  constexpr void tri(Vertex a,Vertex b,Vertex c,bool ink) { quad(a,b,c,c,ink); }
  constexpr void line(Vertex a,Vertex b,bool ink) { quad(a,b,b,b,ink); }
};

constexpr Model carModel(bool player,bool brakes) {
  Model m;
  raceCar::draw(m,player,brakes);
  return m;
}
constexpr Model sceneryModel(unsigned id,int variant) {
  Model m;
  raceScenery::prop(m,id,variant);
  return m;
}

// RaceCar.h describes the shapes in metres. The compiler builds
// each variant here. During a race, switching the brake lights only
// takes a different lookup in the second dimension.
inline constexpr Model vehicles[][2]={{carModel(false,false),carModel(false,true)},
                                     {carModel(true,false),carModel(true,true)}};
inline constexpr Model scenery[][2]={{sceneryModel(0,0),sceneryModel(0,1)},
                                    {sceneryModel(1,0),sceneryModel(1,1)},
                                    {sceneryModel(2,0),sceneryModel(2,1)}};
static_assert(sizeof scenery/sizeof *scenery==raceTracks::count);
} // namespace race
