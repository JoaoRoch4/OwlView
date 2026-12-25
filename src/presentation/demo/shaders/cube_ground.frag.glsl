in vec2 at;
out vec4 pixel;

void main() {
  vec2 from_middle = (at - 0.5) * vec2(world.eye.w, 1.0) / min(world.eye.w, 1.0);
  // The lamp's glow behind the cube, and its warm end below.
  float glow = exp(-dot(from_middle, from_middle) * 0.9);
  vec3 light = mix(vec3(0.018, 0.015, 0.034), vec3(0.07, 0.045, 0.17), glow);
  light += vec3(0.10, 0.018, 0.055) * exp(-dot(from_middle + vec2(0.3, 1.0), from_middle + vec2(0.3, 1.0)) * 1.3);
  pixel = vec4(shown(light) + grain(gl_FragCoord.xy), 1.0);
}
