in vec2 spot;
in vec3 place;
flat in vec3 facing;
flat in vec4 color;
out vec4 pixel;

void main() {
  if (color.w > 0.5 && dot(spot, spot) > 1.0) discard;
  vec3 to_eye = normalize(world.eye.xyz - place);
  vec3 to_lamp = normalize(world.lamp.xyz - place);
  // Paper has two sides: the one the eye sees.
  vec3 n = dot(facing, to_eye) < 0.0 ? -facing : facing;
  float lit = dot(n, to_lamp);
  // From behind, the lamp comes through a little.
  vec3 light = color.rgb * (0.34 + 1.5 * max(lit, 0.0) + 0.45 * max(-lit, 0.0));
  light += vec3(1.0, 0.95, 0.9) * pow(max(dot(n, normalize(to_lamp + to_eye)), 0.0), 40.0) * 1.8;
  pixel = vec4(shown(light), 1.0);
}
