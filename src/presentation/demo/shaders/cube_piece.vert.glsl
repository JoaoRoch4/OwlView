// A piece of confetti an instance, two triangles each.
out vec2 spot;
out vec3 place;
flat out vec3 facing;
flat out vec4 color;

void main() {
  const vec2 kCorners[6] = vec2[](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(-1.0, 1.0),
                                  vec2(-1.0, 1.0), vec2(1.0, -1.0), vec2(1.0, 1.0));
  Piece piece = world.pieces[gl_InstanceID];
  spot = kCorners[gl_VertexID];
  color = piece.color;
  vec2 size = piece.at.w * vec2(1.0, mix(0.58, 1.0, color.w));
  facing = turned(piece.turn, vec3(0.0, 0.0, 1.0));
  place = piece.at.xyz + turned(piece.turn, vec3(spot * size, 0.0));
  gl_Position = world.clip_from_world * vec4(place, 1.0);
}
