// The rounded cube, made here with no buffer of vertices: six faces, each a
// grid whose outer lines bend around the edges. 6 * kSteps * kSteps * 6
// vertices (cubeview.cpp's kCubeVertices).
const int kBend = 5;                // Lines around each edge.
const int kSteps = 2 * kBend + 1;   // Quads across a face.

out vec3 place;         // In the world.
out vec3 facing;
out vec2 spot;          // On the face, -1 to 1.
flat out int face;

float line(int at) {
  float flat_half = kHalf - kRound;
  return at <= kBend ? mix(-kHalf, -flat_half, float(at) / float(kBend))
                     : mix(flat_half, kHalf, float(at - kBend - 1) / float(kBend));
}

void main() {
  const ivec2 kCorners[6] = ivec2[](ivec2(0, 0), ivec2(1, 0), ivec2(0, 1),
                                    ivec2(0, 1), ivec2(1, 0), ivec2(1, 1));
  int quad = gl_VertexID / 6;
  ivec2 cell = ivec2(quad % kSteps, (quad / kSteps) % kSteps) + kCorners[gl_VertexID % 6];
  face = quad / (kSteps * kSteps);
  spot = vec2(line(cell.x), line(cell.y));

  // Seen from outside, spot.x goes right and spot.y up on every face.
  vec3 at = face == 0 ? vec3(kHalf, spot.y, -spot.x)
          : face == 1 ? vec3(-kHalf, spot.y, spot.x)
          : face == 2 ? vec3(spot.x, kHalf, -spot.y)
          : face == 3 ? vec3(spot.x, -kHalf, spot.y)
          : face == 4 ? vec3(spot.x, spot.y, kHalf)
                      : vec3(-spot.x, spot.y, -kHalf);

  // Every point of the flat cube goes to the round one's skin.
  vec3 inner = clamp(at, -(kHalf - kRound), kHalf - kRound);
  vec3 out_from = normalize(at - inner);
  place = (world.world_from_cube * vec4(inner + kRound * out_from, 1.0)).xyz;
  facing = mat3(world.world_from_cube) * out_from;
  gl_Position = world.clip_from_world * vec4(place, 1.0);
}
