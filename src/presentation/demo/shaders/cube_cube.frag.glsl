// The cube: dark glazed stone, and on each face the app's play mark, lit
// from inside.
in vec3 place;
in vec3 facing;
in vec2 spot;
flat in int face;
out vec4 pixel;

const vec3 kMarks[6] = vec3[](vec3(1.00, 0.10, 0.36), vec3(0.06, 0.62, 0.85), vec3(1.00, 0.52, 0.08),
                              vec3(0.12, 0.75, 0.32), vec3(0.42, 0.20, 1.00), vec3(1.00, 0.24, 0.06));

// How far at is from a triangle pointing right, its corners round.
float play(vec2 at) {
  at.y = abs(at.y);
  vec2 past = vec2(-at.x - 0.21, dot(at, vec2(0.5, 0.866)) - 0.21);
  return length(max(past, 0.0)) + min(max(past.x, past.y), 0.0) - 0.07;
}

void main() {
  vec3 n = normalize(facing);
  vec3 to_eye = normalize(world.eye.xyz - place);
  vec3 to_lamp = normalize(world.lamp.xyz - place);
  vec3 mark = kMarks[face];

  float far = play(spot);
  float soft = max(fwidth(far), 1e-4);
  float inside = 1.0 - smoothstep(-soft, soft, far);
  // A thin line of the same light around the face.
  vec2 rim = abs(spot) - 0.74;
  float frame = abs(length(max(rim + 0.1, 0.0)) + min(max(rim.x, rim.y) + 0.1, 0.0) - 0.1);
  float line = 1.0 - smoothstep(0.010 - soft, 0.010 + soft, frame);

  vec3 stone = mix(vec3(0.050, 0.042, 0.095), mark, 0.05);
  float lit = max(dot(n, to_lamp), 0.0);
  vec3 half_way = normalize(to_lamp + to_eye);
  float shine = pow(max(dot(n, half_way), 0.0), 90.0) * lit;
  // Glass at its edge is all mirror.
  float mirrored = 0.05 + 0.95 * pow(1.0 - max(dot(n, to_eye), 0.0), 5.0);

  vec3 light = stone * (0.45 + 3.2 * lit) + vec3(1.0, 0.92, 0.8) * shine * 1.6;
  light += mark * (inside * 1.7 + line * 0.9 + 0.16 * exp(-max(far, 0.0) * 7.0));
  light += room(reflect(-to_eye, n)) * mirrored * 1.4;
  pixel = vec4(shown(light) + grain(gl_FragCoord.xy), 1.0);
}
