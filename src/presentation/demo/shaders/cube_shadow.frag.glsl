in vec2 spot;
flat in float dark;
out vec4 pixel;

void main() {
  float near = max(1.0 - dot(spot, spot), 0.0);
  pixel = vec4(0.0, 0.0, 0.0, dark * near * near);
}
