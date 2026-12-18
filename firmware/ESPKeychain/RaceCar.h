#pragma once

// Local coordinates in metres, measured from the ground below the rear axle.
// The track renderer supplies the vehicle pose, camera and depth test.
namespace raceCar {
struct Vertex { float x,y,z; };  // Right, up, forward.

template<class Mesh>
constexpr void draw(Mesh& mesh, bool player, bool braking) {
  // A low wedge with a dark engine cover and a recessed tail panel.
  mesh.quad({-.96f,.21f,-.48f},{.96f,.21f,-.48f},
            {1,.79f,-.48f},{-1,.79f,-.48f},false);
  mesh.quad({-1,.79f,-.48f},{1,.79f,-.48f},
            {1,.84f,.27f},{-1,.84f,.27f},!player);
  mesh.quad({-1,.84f,.27f},{1,.84f,.27f},
            {.94f,.75f,2.23f},{-.94f,.75f,2.23f},true);
  mesh.quad({-.94f,.75f,2.23f},{.94f,.75f,2.23f},
            {.86f,.50f,2.82f},{-.86f,.50f,2.82f},true);
  mesh.quad({-.86f,.50f,2.82f},{.86f,.50f,2.82f},
            {.86f,.19f,2.82f},{-.86f,.19f,2.82f},false);
  mesh.line({-.96f,.21f,-.48f},{.96f,.21f,-.48f},true);
  mesh.line({-1,.79f,-.48f},{1,.79f,-.48f},true);

  // Floor, axles and transmission tunnel are exposed during a roll.
  mesh.quad({-.96f,.21f,-.48f},{.96f,.21f,-.48f},
            {.86f,.19f,2.82f},{-.86f,.19f,2.82f},false);
  mesh.line({-.81f,.14f,0},{.81f,.14f,0},true);
  mesh.line({-.81f,.14f,2.19f},{.81f,.14f,2.19f},true);
  mesh.quad({-.20f,.14f,0},{.20f,.14f,0},
            {.09f,.14f,2.19f},{-.09f,.14f,2.19f},true);
  mesh.line({-.86f,.19f,2.82f},{.86f,.19f,2.82f},true);

  // Sloped rear glass, roof and windscreen. The taller rival roof helps
  // distinguish traffic from the player's wing even at low resolution.
  const float roof=player?1.35f:1.47f;
  mesh.quad({-.79f,.84f,.27f},{.79f,.84f,.27f},
            {.62f,roof,.96f},{-.62f,roof,.96f},false);
  mesh.quad({-.62f,roof,.96f},{.62f,roof,.96f},
            {.62f,roof,1.58f},{-.62f,roof,1.58f},true);
  mesh.quad({-.62f,roof,1.58f},{.62f,roof,1.58f},
            {.79f,.75f,2.23f},{-.79f,.75f,2.23f},false);
  if(player) {
    mesh.line({.14f,.94f,.39f},{.40f,1.25f,.81f},true);
    mesh.quad({-1.07f,1.08f,-.39f},{1.07f,1.08f,-.39f},
              {1.07f,1.10f,-.12f},{-1.07f,1.10f,-.12f},true);
    mesh.line({-1.07f,1.08f,-.39f},{1.07f,1.08f,-.39f},true);
    mesh.line({-.15f,.44f,-.49f},{.15f,.44f,-.49f},true);
  }

  for(int side=-1;side<=1;side+=2) {
    const float r=float(side);
    mesh.quad({r,.79f,-.48f},{r,.84f,.27f},
              {.94f*r,.75f,2.23f},{.96f*r,.21f,-.48f},true);
    mesh.quad({.96f*r,.21f,-.48f},{.94f*r,.75f,2.23f},
              {.86f*r,.50f,2.82f},{.86f*r,.19f,2.82f},true);
    mesh.tri({r,.84f,.27f},{.79f*r,.84f,.27f},{.62f*r,roof,.96f},true);
    mesh.quad({r,.84f,.27f},{.62f*r,roof,.96f},
              {.62f*r,roof,1.58f},{.79f*r,.75f,2.23f},false);
    mesh.line({.79f*r,.84f,.27f},{.62f*r,roof,.96f},true);
    mesh.line({.96f*r,.21f,-.48f},{r,.79f,-.48f},true);
    mesh.line({.96f*r,.21f,-.48f},{.86f*r,.19f,2.82f},true);
    if(player) mesh.line({.61f*r,.80f,-.25f},{.61f*r,1.08f,-.25f},true);

    // Two tread faces and dark sidewalls on each flank.
    for(int axle=0;axle<2;++axle) {
      const float z=axle*2.19f;
      mesh.quad({1.06f*r,0,z-.28f},{1.06f*r,.59f,z-.28f},
                {1.06f*r,.59f,z+.28f},{1.06f*r,0,z+.28f},false);
      mesh.quad({.78f*r,0,z-.28f},{1.06f*r,0,z-.28f},
                {1.06f*r,.59f,z-.28f},{.78f*r,.59f,z-.28f},false);
      mesh.quad({.78f*r,0,z-.28f},{1.06f*r,0,z-.28f},
                {1.06f*r,0,z+.28f},{.78f*r,0,z+.28f},false);
      mesh.line({1.06f*r,0,z-.28f},{1.06f*r,.52f,z-.28f},true);
      if(player) mesh.line({1.07f*r,.22f,z},{1.07f*r,.40f,z},true);
    }
    const float bottom=braking?.31f:.48f;
    mesh.quad({.40f*r,bottom,-.49f},{.87f*r,bottom,-.49f},
              {.87f*r,.66f,-.49f},{.40f*r,.66f,-.49f},true);
  }
}
}  // namespace raceCar
