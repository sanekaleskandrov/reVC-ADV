// Shared by the PC packer and the S3 reader. These generated constants are
// inputs to the packer only; firmware keeps their types and small index tables.
#pragma once
#include <type_traits>
struct Handling{
    float mass,width,length,comY,comZ,grip,loss,bias,maxSpeed,engine,brake,brakeBias,lock,drag,inertia;
    int gears,drive,boost;
};
namespace Source {
#include "fleet.inc"
#include "parked.inc"
#include "lamps.inc"
#include "directions.inc"
#include "hands.inc"
constexpr Handling handling[]={
#include "handling.inc"
};
}
using Source::WheelSet;
using Source::Parking;
using Source::SmallPoint;
using Source::nearOffsets;
using Source::carOffsets;
using Source::routeStart;
using Source::directions;
using Source::originPoints;
namespace Core {
struct Cars {
    Handling handling[5];
    WheelSet wheels[5];
    Source::Lamp lamps[82][2];
    uint8_t paint[32][160];
};
// Each of the five meshes has fewer than 256 local vertices.
struct Triangle{uint8_t a,b,c,tile,light;};
struct Mesh {
    SmallPoint points[697];
    Triangle triangles[470];
    uint16 base[5];
};
struct Menu {
    uint8_t logo[2162],noise[512],labels[7][252];
};
using ParkingList=Parking[176];
using Weather=uint8_t[24][9];
using Hands=int16[16][12];
using Route=uint8_t[272];
using Path=float[79][3];
static_assert(sizeof(Cars)==6864&&sizeof(Mesh)==6542&&sizeof(ParkingList)==1760);
static_assert(sizeof(Menu)==4438&&sizeof(Hands)==384&&sizeof(Weather)==216);
static_assert(sizeof(Source::handling)==sizeof(Cars::handling)&&sizeof(Source::wheelSets)==sizeof(Cars::wheels));
static_assert(sizeof(Source::lamps)==sizeof(Cars::lamps)&&sizeof(Source::paintTextures)==sizeof(Cars::paint));
static_assert(sizeof(Source::bodiesPts)==sizeof(Mesh::points)&&sizeof(Source::parking)==sizeof(ParkingList));
static_assert(sizeof(Source::handPos)==12*sizeof(Hands)&&sizeof(Source::climate)==5*sizeof(Weather));
}
