// SPDX-License-Identifier: BSD-3-Clause
//
// The demo's cube in the page: the app's shaders
// (src/presentation/demo/shaders), in the language of the web's GPU. A change
// there goes here too. The page brings this text with the demo's pictures
// (web/ts/bundle.mts), so an edit needs only the page reloaded.
//
// What differs: there is no push constant (a draw's first piece is its first
// instance), the item's opacity is the scene graph's, and the pictures' rows
// go down where GL's go up.

const kPieces = 240;     // CubeWorld::kPieces.
const kHalf = 1.0;       // CubeWorld::kHalf.
const kRound = 0.16;     // CubeWorld::kRound.
const kPi = 3.14159265;

struct Piece {
  at: vec4f,     // Where; w: half its longer side.
  turn: vec4f,   // Its quaternion.
  color: vec4f,  // Linear light; w: 1 for a dot, 0 for a strip.
}

// cubepicture.h's World.
struct World {
  view_from_world: mat4x4f,
  world_from_cube: mat4x4f,
  eye: vec4f,       // w: the view's width over its height.
  to_sun: vec4f,
  sunlight: vec4f,  // What a white wall facing the sun sends back; w: 1 for a glass cube.
  wall: array<vec4f, 9>,  // What one sends back otherwise (Environment::wall).
  pieces: array<Piece, kPieces>,
}

@group(0) @binding(0) var<uniform> world: World;
@group(0) @binding(1) var smoothly: sampler;

@group(1) @binding(0) var place_map: texture_2d<f32>;
@group(1) @binding(1) var color_map: texture_2d<f32>;   // sRGB.
@group(1) @binding(2) var normal_map: texture_2d<f32>;  // x: the face's right; y: its up; z: out.
@group(1) @binding(3) var arm_map: texture_2d<f32>;     // Ambient occlusion, roughness, metalness.
@group(1) @binding(4) var behind_map: texture_2d<f32>;  // The confetti behind the cube, alone.

// The place, from its HDRI (environment.h): two turns side by side, rougher
// level after level.
const kBrightest = 16.0;  // Environment::kBrightest.
const kRoughest = 5.0;    // The last level.

const kCorners = array(vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(-1.0, 1.0),
                       vec2f(-1.0, 1.0), vec2f(1.0, -1.0), vec2f(1.0, 1.0));

fn turned(turn: vec4f, at: vec3f) -> vec3f {
  return at + 2.0 * cross(turn.xyz, cross(turn.xyz, at) + turn.w * at);
}

fn cubeTurn() -> mat3x3f {
  let whole = world.world_from_cube;
  return mat3x3f(whole[0].xyz, whole[1].xyz, whole[2].xyz);
}

// On the screen, with no depth: the order of drawing does its work.
fn onScreen(at: vec3f) -> vec4f {
  let clip = world.view_from_world * vec4f(at, 1.0);
  return vec4f(clip.xy, 0.0, clip.w);
}

// What a matte white wall facing n sends back, the sun aside.
fn wallFacing(n: vec3f) -> vec3f {
  let light = world.wall[0].rgb + world.wall[1].rgb * n.y + world.wall[2].rgb * n.z +
              world.wall[3].rgb * n.x + world.wall[4].rgb * (n.x * n.y) +
              world.wall[5].rgb * (n.y * n.z) + world.wall[6].rgb * (3.0 * n.z * n.z - 1.0) +
              world.wall[7].rgb * (n.x * n.z) + world.wall[8].rgb * (n.x * n.x - n.y * n.y);
  return max(light, vec3f(0.0));
}

// Where the light from there is in the place's picture.
fn spotOf(to: vec3f) -> vec2f {
  return vec2f(0.5 + 0.25 * atan2(to.x, -to.z) / kPi, acos(clamp(to.y, -1.0, 1.0)) / kPi);
}

fn lightIn(texel: vec4f) -> vec3f {
  let root = texel.rgb * texel.a;
  return root * root * kBrightest;
}

fn placeLight(spot: vec2f, level: f32) -> vec3f {
  return lightIn(textureSampleLevel(place_map, smoothly, spot, level));
}

// Linear light to the screen: bright spots near white, never cut. Then
// premultiplied.
fn shown(light: vec3f, alpha: f32) -> vec4f {
  return vec4f(pow(1.0 - exp(-light), vec3f(1.0 / 2.2)), 1.0) * alpha;
}

// How far at, in the cube's space, is from its skin (CubeWorld::outside).
fn outside(at: vec3f) -> f32 {
  let over = abs(at) - (kHalf - kRound);
  return length(max(over, vec3f(0.0))) + min(max(over.x, max(over.y, over.z)), 0.0) - kRound;
}

// The outline is always on a rounded edge, where the skin turns away from the
// eye: over the last pixel it fades, and no stairs show.
fn outline(edge: f32) -> f32 {
  return smoothstep(0.0, max(1.5 * fwidth(edge), 1e-4), edge);
}

// --- the place itself, out of focus -----------------------------------------

struct Ground {
  @builtin(position) clip: vec4f,
  @location(0) at: vec2f,  // -1 to 1, y up.
}

@vertex fn ground(@builtin(vertex_index) vertex: u32) -> Ground {
  var corners = kCorners;
  let at = corners[vertex];
  return Ground(vec4f(at, 0.0, 1.0), at);
}

const kHalfAngle = 0.28675;  // tan(CubeWorld's kHalfAngle), the shorter side's.

// Less than one of the screen's steps: a slow gradient shows no bands.
fn grain(at: vec2f) -> f32 {
  return (fract(52.9829189 * fract(dot(at, vec2f(0.06711056, 0.00583715)))) - 0.5) / 255.0;
}

// The picture is wider than the view by far: a texel is many pixels. A cubic
// curve through them, in four reads, where a straight one would show them.
fn curved(spot: vec2f) -> vec3f {
  let size = vec2f(textureDimensions(place_map, 0));
  let texel = spot * size - 0.5;
  let f = fract(texel);
  let base = texel - f + 0.5;
  let g = 1.0 - f;
  let w0 = g * g * g / 6.0;
  let w1 = (4.0 + f * f * (3.0 * f - 6.0)) / 6.0;
  let w3 = f * f * f / 6.0;
  let w2 = 1.0 - w0 - w1 - w3;
  let low = (base - 1.0 + w1 / (w0 + w1)) / size;
  let high = (base + 1.0 + w3 / (w2 + w3)) / size;
  let share = w2 + w3;
  let top = mix(placeLight(low, 0.0), placeLight(vec2f(high.x, low.y), 0.0), share.x);
  let bottom = mix(placeLight(vec2f(low.x, high.y), 0.0), placeLight(high, 0.0), share.x);
  return mix(top, bottom, share.y);
}

@fragment fn groundPixel(in: Ground) -> @location(0) vec4f {
  // The eye looks at the middle of the world.
  let ahead = -normalize(world.eye.xyz);
  let right = normalize(cross(ahead, vec3f(0.0, 1.0, 0.0)));
  let wanted = in.at * vec2f(world.eye.w, 1.0) / min(world.eye.w, 1.0) * kHalfAngle;
  let to = normalize(ahead + right * wanted.x + cross(right, ahead) * wanted.y);
  // Darker towards the corners: the cube is what to look at.
  let kept = 1.0 - 0.45 * smoothstep(0.35, 1.5, length(in.at));
  let pixel = shown(curved(spotOf(to)) * kept, 1.0);
  return vec4f(pixel.rgb + grain(in.clip.xy), 1.0);
}

// --- the confetti: an instance a piece, two triangles each --------------------

struct Paper {
  @builtin(position) clip: vec4f,
  @location(0) spot: vec2f,
  @location(1) place: vec3f,
  @location(2) @interpolate(flat, either) facing: vec3f,
  @location(3) @interpolate(flat, either) color: vec4f,
}

@vertex fn piece(@builtin(vertex_index) vertex: u32, @builtin(instance_index) which: u32) -> Paper {
  var corners = kCorners;
  let one = world.pieces[which];
  var out: Paper;
  out.spot = corners[vertex];
  out.color = one.color;
  let size = one.at.w * vec2f(1.0, mix(0.58, 1.0, one.color.w));
  out.facing = turned(one.turn, vec3f(0.0, 0.0, 1.0));
  out.place = one.at.xyz + turned(one.turn, vec3f(out.spot * size, 0.0));
  out.clip = onScreen(out.place);
  return out;
}

@fragment fn piecePixel(in: Paper) -> @location(0) vec4f {
  // Its edge fades over its last pixel.
  let left = (1.0 - abs(in.spot)) / max(fwidth(in.spot), vec2f(1e-4));
  let round_left = 1.0 - length(in.spot);
  let inside = select(min(left.x, left.y), round_left / max(fwidth(round_left), 1e-4), in.color.w > 0.5);

  let to_eye = normalize(world.eye.xyz - in.place);
  // Paper has two sides: the one the eye sees.
  let n = select(in.facing, -in.facing, dot(in.facing, to_eye) < 0.0);
  let lit = dot(n, world.to_sun.xyz);
  // From behind, the sun comes through a little.
  var light = in.color.rgb * (world.sunlight.rgb * (max(lit, 0.0) + 0.3 * max(-lit, 0.0)) + wallFacing(n));
  light += world.sunlight.rgb * pow(max(dot(n, normalize(world.to_sun.xyz + to_eye)), 0.0), 40.0) * 0.8;
  return shown(light, clamp(inside, 0.0, 1.0));
}

// --- the rounded cube, made here: six faces, each a grid whose outer lines ----
// --- bend around the edges (cubepicture.cpp's kCubeVertices) ------------------

const kBend = 5;               // Quads around each edge.
const kSteps = 2 * kBend + 1;  // Quads across a face.

struct Skin {
  @builtin(position) clip: vec4f,
  @location(0) place: vec3f,    // In the world.
  @location(1) facing: vec3f,
  @location(2) along_u: vec3f,  // The face's right, in the world.
  @location(3) spot: vec2f,     // On the stone's picture.
}

fn line(at: i32) -> f32 {
  let even = kHalf - kRound;
  return select(mix(even, kHalf, f32(at - kBend - 1) / f32(kBend)),
                mix(-kHalf, -even, f32(at) / f32(kBend)), at <= kBend);
}

@vertex fn cube(@builtin(vertex_index) vertex: u32) -> Skin {
  // Each face's right and up, seen from outside; right x up is out.
  var rights = array(vec3f(0.0, 0.0, -1.0), vec3f(0.0, 0.0, 1.0), vec3f(1.0, 0.0, 0.0),
                     vec3f(1.0, 0.0, 0.0), vec3f(1.0, 0.0, 0.0), vec3f(-1.0, 0.0, 0.0));
  var ups = array(vec3f(0.0, 1.0, 0.0), vec3f(0.0, 1.0, 0.0), vec3f(0.0, 0.0, -1.0),
                  vec3f(0.0, 0.0, 1.0), vec3f(0.0, 1.0, 0.0), vec3f(0.0, 1.0, 0.0));
  var corners = kCorners;
  let quad = i32(vertex) / 6;
  let face = quad / (kSteps * kSteps);
  let corner = vec2i(corners[vertex % 6u] * 0.5 + 0.5);
  let cell = vec2i(quad % kSteps, (quad / kSteps) % kSteps) + corner;
  let on = vec2f(line(cell.x), line(cell.y));
  let right = rights[face];
  let up = ups[face];
  let at = right * on.x + up * on.y + cross(right, up) * kHalf;
  // Every point of the sharp cube goes to the round one's skin.
  let inner = clamp(at, vec3f(kRound - kHalf), vec3f(kHalf - kRound));
  let way = normalize(at - inner);

  let turn = cubeTurn();
  var out: Skin;
  // The picture's first row is its top.
  out.spot = vec2f(0.5 + 0.5 * on.x, 0.5 - 0.5 * on.y);
  out.place = turn * (inner + kRound * way);
  out.facing = turn * way;
  out.along_u = turn * right;
  out.clip = onScreen(out.place);
  return out;
}

// The stone, physically based: the maps say what it is, the place's HDRI what
// reaches it.

const kPaler = 2.2;  // The stone's pictures are of a very dark one.

// GGX: how many of the skin's tiny mirrors face halfway to the sun.
fn facingShare(n_h: f32, a: f32) -> f32 {
  let a2 = a * a;
  let d = n_h * n_h * (a2 - 1.0) + 1.0;
  return a2 / (kPi * d * d);
}

// Smith: how many aren't hidden by the others, over 4 n_l n_v.
fn visibleShare(n_l: f32, n_v: f32, a: f32) -> f32 {
  let a2 = a * a;
  return 0.5 / max(n_l * sqrt(n_v * n_v * (1.0 - a2) + a2) + n_v * sqrt(n_l * n_l * (1.0 - a2) + a2), 1e-4);
}

// Fresnel, by Schlick: seen edge on, everything is a mirror.
fn mirrored(straight_on: vec3f, cosine: f32) -> vec3f {
  return straight_on + (1.0 - straight_on) * pow(1.0 - cosine, 5.0);
}

// The three of them over the whole place (Karis's fit for phones).
fn mirroredPlace(straight_on: vec3f, rough: f32, n_v: f32) -> vec3f {
  let r = rough * vec4f(-1.0, -0.0275, -0.572, 0.022) + vec4f(1.0, 0.0425, 1.04, -0.04);
  let k = min(r.x * r.x, exp2(-9.28 * n_v)) * r.x + r.y;
  return straight_on * (-1.04 * k + r.z) + (1.04 * k + r.w);
}

@fragment fn stonePixel(in: Skin) -> @location(0) vec4f {
  let paint = min(pow(textureSample(color_map, smoothly, in.spot).rgb, vec3f(2.2)) * kPaler, vec3f(0.9));
  let arm = textureSample(arm_map, smoothly, in.spot).rgb;
  let rough = clamp(arm.g, 0.05, 1.0);

  let smooth_n = normalize(in.facing);
  let u = normalize(in.along_u - smooth_n * dot(in.along_u, smooth_n));
  let to_eye = normalize(world.eye.xyz - in.place);
  let edge = dot(smooth_n, to_eye);
  // Seen almost edge on, a real bump hides its own far side: the map's tilt
  // fades out there, or it shows as dark dashes.
  let map = textureSample(normal_map, smoothly, in.spot).xyz * 2.0 - 1.0;
  let bump = vec3f(map.xy * smoothstep(0.0, 0.35, edge), map.z);
  let n = normalize(smooth_n * bump.z + u * bump.x + cross(smooth_n, u) * bump.y);

  let l = world.to_sun.xyz;
  let h = normalize(l + to_eye);
  let n_l = max(dot(n, l), 0.0);
  let n_v = max(dot(n, to_eye), 1e-3);
  let a = rough * rough;
  // A bump sees no sun that is behind the face it sits on.
  let risen = clamp(dot(smooth_n, l) * 8.0, 0.0, 1.0);
  let arrives = world.sunlight.rgb * n_l * risen;

  let straight_on = mix(vec3f(0.04), paint, arm.b);
  let of_place = mirroredPlace(straight_on, rough, n_v);
  let matte = paint * (1.0 - arm.b) * (1.0 - of_place);
  let of_sun = mirrored(straight_on, max(dot(h, to_eye), 0.0)) *
               (kPi * facingShare(max(dot(n, h), 0.0), a) * visibleShare(n_l, n_v, a));
  // What is around it, through the cracks' own shadow. A rough skin mirrors
  // more from where it faces.
  let back = normalize(mix(reflect(-to_eye, n), n, a * a));
  let light = (matte + of_sun) * arrives +
              (matte * wallFacing(n) + of_place * placeLight(spotOf(back), rough * kRoughest)) * arm.r;
  return shown(light, outline(edge));
}

// The cube of glass: each pixel follows its ray of light back. Some of it is
// mirrored by the skin, the rest bends in, crosses the cube, and at each wall
// it meets, some goes out to the place and the rest stays inside.

const kGlass = 1.5;                       // How much it bends light.
const kSpread = 0.008;                    // More for blue, less for red.
const kDims = vec3f(0.13, 0.045, 0.06);   // A little of each colour, a unit: thick glass is green.
const kWalls = 3;                         // As many as a ray is followed to.

// The way out from at, on the skin or near it (CubeWorld::outward).
fn outward(at: vec3f) -> vec3f {
  let even = vec3f(kHalf - kRound);
  return normalize(at - clamp(at, -even, even));
}

// How far it is from inside to the skin along way: to the sharp cube's face,
// then back to the round one's. outside() is convex, so Newton's steps never
// pass it.
fn crossing(start: vec3f, way: vec3f) -> f32 {
  let faces = (kHalf - start * sign(way)) / max(abs(way), vec3f(1e-5));
  var far = min(faces.x, min(faces.y, faces.z));
  for (var i = 0; i < 4; i++) {
    let at = start + way * far;
    far -= outside(at) / max(dot(outward(at), way), 0.05);
  }
  return max(far, 0.0);
}

// Schlick, from the angle on the air's side.
fn mirroredShare(cosine: f32) -> f32 {
  return 0.04 + 0.96 * pow(1.0 - clamp(cosine, 0.0, 1.0), 5.0);
}

// The place that way, as sharp as the pixel can show: where the glass bends
// a lot, a pixel sees much of it.
fn placeAt(to: vec3f) -> vec3f {
  let across = length(fwidth(to)) * f32(textureDimensions(place_map, 0).y) / kPi;
  var light = placeLight(spotOf(to), clamp(log2(max(across, 1.0)), 0.0, kRoughest));
  // The sun isn't in the picture. A pixel that sees much of the place has
  // little of it, or the edges would sparkle.
  let sharp = 700.0 / (1.0 + across * across);
  light += world.sunlight.rgb * 0.05 * sharp * pow(max(dot(to, world.to_sun.xyz), 0.0), sharp);
  return min(light, vec3f(kBrightest));
}

// A way out of the glass, or fallback where the light is too slanted to go.
fn or(way: vec3f, fallback: vec3f) -> vec3f {
  return select(fallback, way, dot(way, way) > 0.0);
}

@fragment fn glassPixel(in: Skin) -> @location(0) vec4f {
  let turn = cubeTurn();
  let cube_from_world = transpose(turn);
  var at = cube_from_world * in.place;
  var way = cube_from_world * normalize(in.place - world.eye.xyz);
  var n = outward(at);
  let edge = dot(n, -way);

  let kept = mirroredShare(edge);
  var light = placeAt(turn * reflect(way, n)) * kept;

  var left = vec3f(1.0 - kept);  // Of the light, still on its way.
  way = refract(way, n, 1.0 / kGlass);
  for (var wall = 0; wall < kWalls; wall++) {
    let far = crossing(at, way);
    at += way * far;
    left *= exp(-kDims * far);
    n = outward(at);
    let out_way = refract(way, -n, kGlass);
    let stays = select(1.0, mirroredShare(dot(out_way, n)), dot(out_way, out_way) > 0.0);
    let to = turn * or(out_way, way);
    var seen = placeAt(to);
    if (wall == 0) {
      // The colours part a little.
      seen.r = placeAt(or(turn * refract(way, -n, kGlass - kSpread), to)).r;
      seen.b = placeAt(or(turn * refract(way, -n, kGlass + kSpread), to)).b;
      // The confetti behind, about where the ray meets it.
      let met = world.view_from_world * vec4f(turn * at + to * 1.6, 1.0);
      let spot = 0.5 + vec2f(0.5, -0.5) * met.xy / max(met.w, 1e-3);
      let piece = textureSampleLevel(behind_map, smoothly, spot, 0.0);
      let ahead = smoothstep(0.0, 0.3, dot(to, -normalize(world.eye.xyz)));
      let within = step(vec2f(0.0), spot) * step(spot, vec2f(1.0));
      let hides = piece.a * ahead * within.x * within.y;
      // Back from the screen's code to light (shown).
      let code = clamp(piece.rgb / max(piece.a, 1e-3), vec3f(0.0), vec3f(0.99));
      seen = mix(seen, -log(1.0 - pow(code, vec3f(2.2))), hides);
    }
    light += left * seen * (1.0 - stays);
    left *= stays;
    way = reflect(way, -n);
  }
  // What is still inside comes from everywhere.
  light += left * wallFacing(turn * way);
  return shown(light, outline(edge));
}

// --- the shadow each piece casts on the cube ----------------------------------

// Where the sun's ray through it meets a face, a soft spot, wider and fainter
// the further the piece is, and longer the lower the sun is over the face.
struct Shade {
  @builtin(position) clip: vec4f,
  @location(0) spot: vec2f,  // From the middle, in units.
  @location(1) at: vec3f,    // In the cube's space.
  @location(2) @interpolate(flat, either) shadow: vec3f,  // Dark up to here, none from here, how dark.
}

const kLongest = 2.5;  // Times as long as wide.

@vertex fn shadow(@builtin(vertex_index) vertex: u32, @builtin(instance_index) which: u32) -> Shade {
  var corners = kCorners;
  var out: Shade;
  out.clip = vec4f(2.0, 2.0, 0.0, 1.0);  // Out of the view.
  let piece = world.pieces[which].at;
  let turn = cubeTurn();
  let cube_from_world = transpose(turn);
  let start = cube_from_world * piece.xyz;
  var ray = -(cube_from_world * world.to_sun.xyz);
  ray += vec3f(1e-4) * (step(vec3f(0.0), ray) * 2.0 - 1.0);
  // Into the last of the three pairs of faces, before out of the first.
  let enter = (-kHalf * sign(ray) - start) / ray;
  let leave = (kHalf * sign(ray) - start) / ray;
  let far = max(enter.x, max(enter.y, enter.z));
  if (piece.w <= 0.0 || far < -0.05 || far > min(leave.x, min(leave.y, leave.z))) {
    return out;
  }
  let n = -sign(ray) * select(vec3f(0.0), vec3f(1.0), enter == vec3f(far));
  let middle = start + ray * far;
  if (dot(cube_from_world * world.eye.xyz - middle, n) <= 0.0) {
    return out;  // Seen from inside.
  }

  let soft = 0.012 + 0.10 * max(far, 0.0);  // The sun isn't a point.
  let size = 0.8 * piece.w;
  // Only the sun's share of the light on that face goes.
  let down = -dot(ray, n);
  let sun = world.sunlight.rgb * down;
  let share = dot(sun, vec3f(1.0)) / max(dot(sun + wallFacing(turn * n), vec3f(1.0)), 1e-4);
  let faint = size / (size + 0.6 * soft);
  out.shadow = vec3f(max(size - soft, 0.0), size + soft, share * faint * faint);
  out.spot = corners[vertex] * out.shadow.y;
  // Along the ray's way over the face, and across it.
  let along = normalize(ray + n * down + n.yzx * 1e-3);
  out.at = middle + along * out.spot.x * min(1.0 / max(down, 1e-3), kLongest) + cross(n, along) * out.spot.y;
  out.clip = onScreen(turn * out.at);
  return out;
}

@fragment fn shadowPixel(in: Shade) -> @location(0) vec4f {
  // None where the round edge has left the face's plane.
  let on = 1.0 - smoothstep(0.004, 0.05, outside(in.at));
  let dark = in.shadow.z * (1.0 - smoothstep(in.shadow.x, in.shadow.y, length(in.spot))) * on;
  // Glass has little of its own to darken.
  return vec4f(0.0, 0.0, 0.0, dark * mix(1.0, 0.35, world.sunlight.w));
}
