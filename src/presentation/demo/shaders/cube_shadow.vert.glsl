// The shadow a piece near the cube leaves on its skin: a soft spot under it,
// wider and fainter the higher it is.
out vec2 spot;
flat out float dark;

const float kReach = 0.7;  // From here up, none.

void main() {
  const vec2 kCorners[6] = vec2[](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(-1.0, 1.0),
                                  vec2(-1.0, 1.0), vec2(1.0, -1.0), vec2(1.0, 1.0));
  Piece piece = world.pieces[gl_InstanceID];
  vec3 within = transpose(mat3(world.world_from_cube)) * piece.at.xyz;
  vec3 inner = clamp(within, -(kHalf - kRound), kHalf - kRound);
  vec3 way = within - inner;
  float gap = length(way) - kRound;
  spot = kCorners[gl_VertexID];
  dark = 0.75 * pow(clamp(1.0 - gap / kReach, 0.0, 1.0), 2.0);
  if (dark <= 0.0 || piece.at.w <= 0.0 || gap < -0.1) {
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);  // Out of the view.
    return;
  }
  vec3 n = way / max(length(way), 1e-4);
  vec3 across = normalize(abs(n.y) < 0.9 ? cross(n, vec3(0.0, 1.0, 0.0)) : cross(n, vec3(1.0, 0.0, 0.0)));
  float wide = piece.at.w * 1.35 + gap * 0.35;
  vec3 at = inner + n * (kRound + 0.006) + (across * spot.x + cross(n, across) * spot.y) * wide;
  gl_Position = world.clip_from_world * (world.world_from_cube * vec4(at, 1.0));
}
