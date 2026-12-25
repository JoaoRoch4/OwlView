#version 300 es
// SPDX-License-Identifier: BSD-3-Clause
//
// What every shader of the demo starts with (cubeview.cpp puts it before
// each): the world, as CubeView's Block fills it. OpenGL ES 3.0, so the page
// in the browser (web/) draws it too.
precision highp float;
precision highp int;

const int kPieces = 240;     // CubeWorld::kPieces.
const float kHalf = 1.0;     // CubeWorld::kHalf.
const float kRound = 0.16;   // CubeWorld::kRound.
const float kPi = 3.14159265;

struct Piece {
  vec4 at;     // Where; w: half its longer side.
  vec4 turn;   // Its quaternion.
  vec4 color;  // Linear light; w: 1 for a dot, 0 for a strip.
};

layout(std140) uniform World {
  mat4 clip_from_world;
  mat4 world_from_cube;
  vec4 eye;   // w: the view's width over its height.
  vec4 lamp;  // w: the seconds gone by.
  Piece pieces[kPieces];
} world;

vec3 turned(vec4 turn, vec3 at) {
  return at + 2.0 * cross(turn.xyz, cross(turn.xyz, at) + turn.w * at);
}

// Linear light to the screen: bright spots near white, never cut.
vec3 shown(vec3 light) { return pow(1.0 - exp(-light), vec3(1.0 / 2.2)); }

// Less than one of the screen's steps: a slow gradient shows no bands.
float grain(vec2 at) {
  return (fract(52.9829189 * fract(dot(at, vec2(0.06711056, 0.00583715)))) - 0.5) / 255.0;
}

// What the cube mirrors: a dim room, and a window of light over the lamp.
vec3 room(vec3 to) {
  vec3 light = mix(vec3(0.035, 0.025, 0.07), vec3(0.16, 0.13, 0.34), smoothstep(-0.4, 0.9, to.y));
  vec3 side = normalize(world.lamp.xyz);
  float panel = smoothstep(0.80, 0.90, dot(to, side));
  float low = smoothstep(0.55, 0.95, dot(to, normalize(vec3(-0.9, 0.05, 0.6))));
  return light + panel * vec3(2.4, 2.1, 1.9) + low * vec3(0.55, 0.12, 0.42);
}
