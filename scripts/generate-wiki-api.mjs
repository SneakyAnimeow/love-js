#!/usr/bin/env node
/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { createRequire } from 'node:module';
import { readFileSync } from 'node:fs';
import { mkdir, writeFile } from 'node:fs/promises';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

// ---------------------------------------------------------------------------
// Resolve TypeScript (works from the repo root or from wiki/)
// ---------------------------------------------------------------------------

const require = createRequire(import.meta.url);

function resolveTypeScript() {
  const candidates = [
    '../wiki/node_modules/typescript',
    'typescript',
    '../../node_modules/typescript',
  ];

  for (const candidate of candidates) {
    try {
      const resolved = require(candidate);
      if (resolved && typeof resolved.createSourceFile === 'function') {
        return resolved;
      }
    } catch {
      // Try the next candidate.
    }
  }

  throw new Error(
    'Unable to resolve the "typescript" package. Tried: ' + candidates.join(', ')
  );
}

const ts = resolveTypeScript();

const __dirname = dirname(fileURLToPath(import.meta.url));
const ROOT = resolve(__dirname, '..');
const TYPES_DIR = join(ROOT, 'packages', 'love', 'types');
const API_DIR = join(ROOT, 'wiki', 'api');
const SIDEBAR_PATH = join(ROOT, 'wiki', '.vitepress', 'api-sidebar.json');

const TYPE_FILES = [
  'love.d.ts',
  'love-base.d.ts',
  'love-graphics-math.d.ts',
  'love-core-extra.d.ts',
  'love-d3.d.ts',
  'd3.d.ts',
  'enet.d.ts',
  'socket.d.ts',
  'utf8.d.ts',
];

const CORE_MODULES = [
  'audio',
  'd3',
  'data',
  'event',
  'filesystem',
  'font',
  'graphics',
  'image',
  'joystick',
  'keyboard',
  'math',
  'mouse',
  'physics',
  'sound',
  'system',
  'thread',
  'timer',
  'touch',
  'video',
  'window',
];

const EXTRA_MODULES = ['enet', 'socket', 'utf8'];

// ---------------------------------------------------------------------------
// Symbol -> page assignment (canonical location for every exported symbol)
// ---------------------------------------------------------------------------

const PAGE_ASSIGNMENTS = {
  love: {
    interfaces: [
      'LoveObject',
      'LoveData',
      'Love',
      'LoveWindowConfig',
      'LoveModulesConfig',
      'LoveConfig',
      'LoveModuleMap',
    ],
    types: [
      'BinaryInput',
      'Vector2',
      'RGB',
      'RGBA',
      'Matrix4',
      'ColorInput',
      'ColoredString',
      'ColoredStringInput',
      'VerticesInput',
      'BinaryDataInput',
      'Triangle',
      'LoveVariant',
    ],
    functions: ['bootAndRun'],
    variables: [],
  },
  data: {
    interfaces: ['ByteData', 'DataView', 'CompressedData', 'LoveDataModule'],
    types: ['ContainerType', 'CompressFormat', 'EncodeFormat', 'HashFunction'],
    functions: [],
    variables: [],
  },
  math: {
    interfaces: ['RandomGenerator', 'BezierCurve', 'Transform', 'LoveMathModule'],
    types: [
      'MatrixLayout',
      'Matrix4Input',
      'BezierVertices',
      'GammaColor1',
      'GammaColor2',
      'GammaColor3',
      'GammaColor4',
      'LoveMath',
    ],
    functions: [],
    variables: [],
  },
  image: {
    interfaces: ['ImageData', 'CompressedImageData', 'LoveImageModule'],
    types: ['PixelFormat', 'EncodedImageFormat', 'LoveImage'],
    functions: [],
    variables: [],
  },
  font: {
    interfaces: ['GlyphData', 'Rasterizer', 'Font', 'LoveFontModule'],
    types: ['Hinting', 'LoveFont'],
    functions: [],
    variables: [],
  },
  window: {
    interfaces: [
      'WindowSettings',
      'FullscreenMode',
      'LoveWindowModule',
    ],
    types: [
      'FullscreenType',
      'MessageBoxType',
      'WindowSettingsInput',
      'LoveWindow',
    ],
    functions: [],
    variables: [],
  },
  graphics: {
    interfaces: [
      'Drawable',
      'Texture',
      'Image',
      'Canvas',
      'Quad',
      'Text',
      'Shader',
      'SpriteBatch',
      'Mesh',
      'ParticleSystem',
      'Video',
      'VertexAttributeFormat',
      'ImageSettings',
      'CanvasSettings',
      'GraphicsStats',
      'GraphicsSystemLimits',
      'GraphicsSupported',
      'ShaderStageCode',
      'NewVideoSettings',
      'LoveGraphicsModule',
    ],
    types: [
      'DrawMode',
      'ArcMode',
      'BlendMode',
      'BlendAlphaMode',
      'StackType',
      'LineStyle',
      'LineJoin',
      'AlignMode',
      'CompareMode',
      'StencilAction',
      'TextureType',
      'FilterMode',
      'WrapMode',
      'CanvasMipmapMode',
      'VertexUsage',
      'MeshDrawMode',
      'VertexDataType',
      'AttributeStep',
      'IndexDataType',
      'CullMode',
      'Winding',
      'ParticleDistribution',
      'InsertMode',
      'ShaderLanguage',
      'VertexAttributeFormatInput',
      'ShaderCodeSet',
      'ShaderUniformValue',
      'StandardVertex',
      'ColoredPoint',
      'VideoSourceInput',
      'LoveGraphics',
    ],
    functions: [],
    variables: [],
  },
  filesystem: {
    interfaces: ['FileInfo', 'FileData', 'File', 'DroppedFile', 'LoveFilesystem'],
    types: ['FileType', 'FileMode', 'FileBufferMode'],
    functions: [],
    variables: [],
  },
  timer: {
    interfaces: ['LoveTimer'],
    types: [],
    functions: [],
    variables: [],
  },
  system: {
    interfaces: ['LoveSystem'],
    types: ['PowerState'],
    functions: [],
    variables: [],
  },
  event: {
    interfaces: ['LoveEvent'],
    types: ['EventMessage'],
    functions: [],
    variables: [],
  },
  keyboard: {
    interfaces: ['LoveKeyboard'],
    types: ['KeyConstant', 'Scancode'],
    functions: [],
    variables: [],
  },
  mouse: {
    interfaces: ['Cursor', 'LoveMouse'],
    types: ['SystemCursor', 'CursorType'],
    functions: [],
    variables: [],
  },
  joystick: {
    interfaces: ['Joystick', 'LoveJoystick'],
    types: [
      'HatDirection',
      'GamepadAxis',
      'GamepadButton',
      'GamepadInput',
      'JoystickInputType',
      'GamepadMapping',
    ],
    functions: [],
    variables: [],
  },
  touch: {
    interfaces: ['LoveTouch'],
    types: ['TouchId'],
    functions: [],
    variables: [],
  },
  sound: {
    interfaces: ['Decoder', 'SoundData', 'LoveSound'],
    types: ['SoundSource'],
    functions: [],
    variables: [],
  },
  audio: {
    interfaces: [
      'Source',
      'RecordingDevice',
      'FilterSettings',
      'EffectSettings',
      'LoveAudio',
    ],
    types: [
      'SourceType',
      'SourceUnit',
      'DistanceModel',
      'FilterType',
      'EffectType',
      'EffectWaveform',
    ],
    functions: [],
    variables: [],
  },
  video: {
    interfaces: ['VideoStream', 'LoveVideo'],
    types: [],
    functions: [],
    variables: [],
  },
  physics: {
    interfaces: [
      'Shape',
      'CircleShape',
      'PolygonShape',
      'EdgeShape',
      'ChainShape',
      'World',
      'Body',
      'Fixture',
      'Contact',
      'Joint',
      'DistanceJoint',
      'FrictionJoint',
      'GearJoint',
      'MotorJoint',
      'MouseJoint',
      'PrismaticJoint',
      'PulleyJoint',
      'RevoluteJoint',
      'RopeJoint',
      'WeldJoint',
      'WheelJoint',
      'LovePhysics',
    ],
    types: [
      'BodyType',
      'ShapeKind',
      'JointKind',
      'PhysicsPointsInput',
      'ContactCallback',
      'PostSolveCallback',
      'ContactFilterCallback',
      'QueryBoundingBoxCallback',
      'RayCastCallback',
    ],
    functions: [],
    variables: [],
  },
  thread: {
    interfaces: ['Channel', 'LoveThread', 'LoveThreadModule'],
    types: ['ThreadSource'],
    functions: [],
    variables: [],
  },
  enet: {
    interfaces: ['ENetHost', 'ENetPeer', 'LoveEnet'],
    types: ['ENetPacketFlag', 'ENetPeerState', 'ENetEvent'],
    functions: [],
    variables: ['enet'],
  },
  socket: {
    interfaces: ['CompatUdpSocket', 'CompatTcpSocket', 'LoveCompatSocket'],
    types: [],
    functions: ['gettime', 'sleep', 'udp', 'tcp'],
    variables: ['dns', 'socket'],
  },
  utf8: {
    interfaces: ['LoveCompatUtf8'],
    types: [],
    functions: ['char', 'codes', 'codepoint', 'len', 'offset'],
    variables: ['charpattern', 'utf8'],
  },
  d3: {
    interfaces: [
      'LoveD3Module',
      'D3Pass',
      'D3Camera',
      'D3OrbitController',
      'D3FPSController',
      'D3Material',
      'D3Model',
      'D3ShadowMap',
      'D3ShadowPassHelper',
      'D3LightManager',
      'D3Light',
      'D3PhysicsModule',
      'D3World',
      'D3Collider',
      'D3Joint',
      'D3Vec2',
      'D3Vec3',
      'D3Vec4',
      'D3Quat',
      'D3Mat4',
      'D3Ray',
      'D3AABB',
      'D3MathModule',
      'D3CameraOptions',
      'D3OrbitControllerOptions',
      'D3FPSControllerOptions',
      'D3MaterialOptions',
      'D3LightOptions',
      'D3FogConfig',
      'D3FogOptions',
      'D3SkyboxOptions',
      'D3BillboardOptions',
      'D3RenderTarget',
      'D3RenderPassOptions',
      'D3GeometryData',
      'D3GeometryLike',
      'D3ShaderCache',
      'D3PrimitiveMeshCache',
      'D3ParsedPrimitive',
      'D3ParsedMesh',
      'D3ParsedMaterial',
      'D3ParsedTexture',
      'D3ParsedNode',
      'D3ParsedSkin',
      'D3ParsedAnimChannel',
      'D3ParsedAnimation',
      'D3ParsedModelData',
      'D3PlayAnimationOptions',
      'D3ModelOptions',
      'D3NodeTransform',
      'D3BoundingBox',
      'D3ModelDrawPrimitive',
      'D3ModelDrawCall',
      'D3ShadowMapOptions',
      'D3WorldOptions',
      'D3ColliderOptions',
      'D3JointOptions',
      'D3Pose',
      'D3RaycastHit',
      'D3ContactInfo',
      'D3ContactCallback',
      'D3WorldCallbacks',
    ],
    types: [
      'D3CullMode',
      'D3RGBA',
      'D3LightType',
      'D3Color3',
      'D3ShaderKind',
      'D3VertexFormat',
      'D3PrimitiveKind',
      'D3VertexRow',
      'D3MeshVerticesInput',
      'D3IndicesInput',
      'D3MotionType',
      'D3ColliderShapeType',
      'D3JointType',
      'D3Vec3Input',
      'D3QuatInput',
      'D3TagFilter',
      'D3RenderTargetOptions',
      'D3CubeImageFace',
      'D3CubeImageFaces',
    ],
    functions: [],
    variables: ['d3'],
  },
};

// Base types also appear on the root page, and the graphics Font object is also
// referenced from the graphics module page.
const EXTRA_INTERFACE_RENDER = {
  love: ['ByteData', 'DataView', 'CompressedData', 'FileData'],
  graphics: ['Font'],
};

// ---------------------------------------------------------------------------
// Curated module metadata
// ---------------------------------------------------------------------------

const MODULE_META = {
  love: {
    title: 'love (Root & Config)',
    heading: 'love (Root & Config)',
    description:
      'The root LÖVE interfaces: version helpers, module access, game callbacks, configuration objects, and the base Object/Data classes shared by every module.',
    snippet: `import love from "@love-js/love";

love.load = () => {
  console.log("LÖVE", love.getVersion());
};

love.update = (dt) => {
  console.log(love.timer.getFPS(), dt);
};`,
  },
  audio: {
    title: 'love.audio',
    description:
      'Play, mix, and record sound. Provides audio sources, queueable streaming, filters, effects, and recording devices.',
    snippet: `import love from "@love-js/love";

const source = love.audio.newSource("music.ogg", "stream");
source.setLooping(true);
source.setVolume(0.8);
source.play();`,
    moduleInterface: 'LoveAudio',
  },
  d3: {
    title: 'love.d3',
    description:
      'Built-in LÖVR-inspired 3D graphics & physics engine on OpenGL 3.3: PBR shading, cameras, skyboxes, directional shadows, native C++ glTF/OBJ/STL models with skeletal skinning, and native JoltPhysics 3D.',
    snippet: `import love from "@love-js/love";

love.draw = () => {
  love.d3.render((pass) => {
    pass.skybox();
    pass.setColor(0.95, 0.3, 0.5, 1);
    pass.box(0, 0.5, 0, 1, 1, 1);
  });
  love.graphics.print("2D HUD on top of 3D!", 16, 16);
};`,
    moduleInterface: 'LoveD3Module',
  },
  data: {
    title: 'love.data',
    description:
      'Create and transform binary data, compress and encode buffers, hash bytes, and pack or unpack structured values.',
    snippet: `import love from "@love-js/love";

const bytes = love.data.newByteData("hello");
const encoded = love.data.encode("string", "base64", bytes);
const digest = love.data.hash("sha256", bytes);`,
    moduleInterface: 'LoveDataModule',
  },
  event: {
    title: 'love.event',
    description:
      'Pump and poll LÖVE events, push custom events, clear the queue, and quit or restart the application.',
    snippet: `import love from "@love-js/love";

love.event.pump();
for (const [name, ...args] of love.event.poll()) {
  if (name === "quit") break;
}`,
    moduleInterface: 'LoveEvent',
  },
  filesystem: {
    title: 'love.filesystem',
    description:
      'Read, write, mount, and inspect files inside the LÖVE virtual filesystem, source archive, and save directory.',
    snippet: `import love from "@love-js/love";

const result = love.filesystem.read("save.json");
if (result[0] !== null) {
  console.log(result[0]);
}
love.filesystem.write("save.json", JSON.stringify({ level: 3 }));`,
    moduleInterface: 'LoveFilesystem',
  },
  font: {
    title: 'love.font',
    description:
      'Create rasterizers and glyph data and build Font objects for text rendering in love.graphics.',
    snippet: `import love from "@love-js/love";

const rasterizer = love.font.newRasterizer("font.ttf", 16);
const glyph = rasterizer.getGlyphData("A");
console.log(glyph.getDimensions());`,
    moduleInterface: 'LoveFontModule',
  },
  graphics: {
    title: 'love.graphics',
    description:
      'Draw shapes, images, text, meshes, shaders, canvases, particle systems, and video with LÖVE\'s 2D renderer.',
    snippet: `import love from "@love-js/love";

love.draw = () => {
  love.graphics.clear(0.1, 0.1, 0.15);
  love.graphics.setColor(1, 0.4, 0.2);
  love.graphics.circle("fill", 400, 300, 80);
};`,
    moduleInterface: 'LoveGraphicsModule',
  },
  image: {
    title: 'love.image',
    description:
      'Load compressed images and manipulate raw pixel data with ImageData and CompressedImageData.',
    snippet: `import love from "@love-js/love";

const imageData = love.image.newImageData(64, 64);
imageData.mapPixel((x, y, r, g, b, a) => [255, 0, 0, a]);
const png = imageData.encode("png");`,
    moduleInterface: 'LoveImageModule',
  },
  joystick: {
    title: 'love.joystick',
    description:
      'Enumerate connected joysticks and gamepads and read axes, buttons, hats, mappings, and vibration.',
    snippet: `import love from "@love-js/love";

for (const joystick of love.joystick.getJoysticks()) {
  if (joystick.isGamepad()) {
    console.log(joystick.getGUID(), joystick.getGamepadAxis("leftx"));
  }
}`,
    moduleInterface: 'LoveJoystick',
  },
  keyboard: {
    title: 'love.keyboard',
    description:
      'Query key and scancode state, translate between keys and scancodes, and configure text input.',
    snippet: `import love from "@love-js/love";

if (love.keyboard.isDown("escape")) {
  love.event.quit();
}
const scancode = love.keyboard.getScancodeFromKey("space");`,
    moduleInterface: 'LoveKeyboard',
  },
  math: {
    title: 'love.math',
    description:
      'Generate random numbers, transforms, Bézier curves, noise, triangulation, and color conversions.',
    snippet: `import love from "@love-js/love";

const rng = love.math.newRandomGenerator(42);
const value = rng.random(1, 100);
const curve = love.math.newBezierCurve(0, 0, 50, 100, 100, 0);`,
    moduleInterface: 'LoveMathModule',
  },
  mouse: {
    title: 'love.mouse',
    description:
      'Read mouse position and buttons, control visibility, grab, relative mode, and system or image cursors.',
    snippet: `import love from "@love-js/love";

const [x, y] = love.mouse.getPosition();
love.mouse.setVisible(true);
const cursor = love.mouse.getSystemCursor("hand");
love.mouse.setCursor(cursor);`,
    moduleInterface: 'LoveMouse',
  },
  physics: {
    title: 'love.physics',
    description:
      'Simulate rigid bodies, shapes, fixtures, joints, contacts, queries, and ray casts with Box2D.',
    snippet: `import love from "@love-js/love";

const world = love.physics.newWorld(0, 9.81 * 64, true);
const body = love.physics.newBody(world, 400, 100, "dynamic");
const shape = love.physics.newCircleShape(24);
const fixture = love.physics.newFixture(body, shape, 1);
world.update(1 / 60);`,
    moduleInterface: 'LovePhysics',
  },
  sound: {
    title: 'love.sound',
    description:
      'Decode audio files and create SoundData or streaming Decoder objects for love.audio.',
    snippet: `import love from "@love-js/love";

const decoder = love.sound.newDecoder("music.ogg");
const soundData = love.sound.newSoundData(decoder);
console.log(soundData.getDuration(), soundData.getSampleRate());`,
    moduleInterface: 'LoveSound',
  },
  system: {
    title: 'love.system',
    description:
      'Query OS and hardware details, open URLs, access the clipboard, check power state, and vibrate.',
    snippet: `import love from "@love-js/love";

console.log(love.system.getOS(), love.system.getProcessorCount());
love.system.setClipboardText("hello");
love.system.openURL("https://love2d.org");`,
    moduleInterface: 'LoveSystem',
  },
  thread: {
    title: 'love.thread',
    description:
      'Run worker threads and communicate with Channel objects across threads.',
    snippet: `import love from "@love-js/love";

const channel = love.thread.newChannel();
channel.push("ready");
const value = channel.demand(1);`,
    moduleInterface: 'LoveThreadModule',
  },
  timer: {
    title: 'love.timer',
    description:
      'Measure delta time, FPS, and elapsed time, and sleep or step the scheduler.',
    snippet: `import love from "@love-js/love";

const dt = love.timer.getDelta();
const fps = love.timer.getFPS();
console.log(dt, fps);`,
    moduleInterface: 'LoveTimer',
  },
  touch: {
    title: 'love.touch',
    description:
      'Read active touch points and their positions and pressure.',
    snippet: `import love from "@love-js/love";

for (const id of love.touch.getTouches()) {
  const [x, y] = love.touch.getPosition(id);
  console.log(id, x, y, love.touch.getPressure(id));
}`,
    moduleInterface: 'LoveTouch',
  },
  video: {
    title: 'love.video',
    description:
      'Open and control video streams for playback with Video objects in love.graphics.',
    snippet: `import love from "@love-js/love";

const stream = love.video.newVideoStream("clip.ogv");
const video = love.graphics.newVideo(stream);
video.play();
love.graphics.draw(video, 100, 100);`,
    moduleInterface: 'LoveVideo',
  },
  window: {
    title: 'love.window',
    description:
      'Create and manage the application window, display modes, icons, DPI scaling, and message boxes.',
    snippet: `import love from "@love-js/love";

love.window.setMode(1280, 720, { resizable: true, vsync: true });
love.window.setTitle("My LOVE Game");
const [w, h] = love.window.getMode();
console.log(w, h);`,
    moduleInterface: 'LoveWindowModule',
  },
  enet: {
    title: 'love/enet',
    description:
      'Low-level ENet multiplayer networking bindings: hosts, peers, packets, and service events.',
    snippet: `import enet from "@love-js/love/enet";

const host = enet.host_create("localhost:6789", 8);
let event = host.service(1000);
while (event) {
  if (event.type === "receive") console.log(event.data);
  event = host.service(1000);
}`,
    moduleInterface: 'LoveEnet',
    defaultExport: 'enet',
    importPath: '@love-js/love/enet',
  },
  socket: {
    title: 'love/socket',
    description:
      'Compatibility shim for the LuaSocket-style API: UDP and TCP sockets, DNS helpers, and timing functions.',
    snippet: `import socket from "@love-js/love/socket";

const udp = socket.udp();
await udp.setsockname("127.0.0.1", 0);
await udp.sendto("ping", "127.0.0.1", 9000);
const [data, ip, port] = udp.receivefrom();
udp.close();`,
    moduleInterface: 'LoveCompatSocket',
    defaultExport: 'socket',
    importPath: '@love-js/love/socket',
  },
  utf8: {
    title: 'love/utf8',
    description:
      'Compatibility shim for Lua\'s utf8 library-style helpers: encode, decode, and iterate UTF-8 codepoints.',
    snippet: `import utf8 from "@love-js/love/utf8";

const text = utf8.char(72, 105);
const codepoints = utf8.codepoint(text);
for (const [code, position] of utf8.codes(text)) {
  console.log(code, position);
}`,
    moduleInterface: 'LoveCompatUtf8',
    defaultExport: 'utf8',
    importPath: '@love-js/love/utf8',
  },
};

// ---------------------------------------------------------------------------
// Parsing / extraction
// ---------------------------------------------------------------------------

let declarationOrder = 0;

const interfaces = new Map();
const typeAliases = new Map();
const functions = new Map();
const variables = new Map();
const defaultExports = new Map();

function hasModifier(node, kind) {
  return Boolean(node.modifiers && node.modifiers.some((m) => m.kind === kind));
}

function getJsDoc(node) {
  if (typeof ts.getJSDocCommentsAndTags !== 'function') return null;
  const docs = ts
    .getJSDocCommentsAndTags(node)
    .filter((item) => ts.isJSDoc(item));

  const texts = [];
  for (const doc of docs) {
    const comment = doc.comment;
    let text = '';
    if (typeof comment === 'string') {
      text = comment.trim();
    } else if (Array.isArray(comment)) {
      text = comment
        .map((part) => (typeof part === 'string' ? part : part.text || ''))
        .join('')
        .trim();
    }
    if (!text) continue;
    // Ignore the file-level MIT license header that TS may attach to the first
    // declaration in a .d.ts file.
    if (/Copyright \(c\)/i.test(text) || /This file is part of love-js/i.test(text)) {
      continue;
    }
    texts.push(text);
  }

  return texts.length > 0 ? texts.join('\n\n') : null;
}

function normalizeNodeText(node, sourceFile) {
  const raw = node.getText(sourceFile).trim();
  const start = node.getStart(sourceFile);
  const column = sourceFile.getLineAndCharacterOfPosition(start).character;
  const lines = raw.split(/\r?\n/);
  if (lines.length === 1) return lines[0];

  return [
    lines[0],
    ...lines.slice(1).map((line) => {
      const leading = line.match(/^ */)[0].length;
      const cut = Math.min(column, leading);
      return line.slice(cut);
    }),
  ].join('\n');
}

function indentLines(text, indent) {
  return text
    .split('\n')
    .map((line) => (line.length > 0 ? indent + line : line))
    .join('\n');
}

function extractInterface(node, sourceFile, file) {
  const name = node.name.getText(sourceFile);
  const typeParams = node.typeParameters
    ? `<${node.typeParameters.map((p) => p.getText(sourceFile)).join(', ')}>`
    : '';
  const extendsList = [];
  for (const clause of node.heritageClauses || []) {
    if (clause.token === ts.SyntaxKind.ExtendsKeyword) {
      for (const type of clause.types) {
        extendsList.push(type.getText(sourceFile));
      }
    }
  }

  const groups = [];
  const methodGroups = new Map();

  for (const member of node.members) {
    if (ts.isMethodSignature(member) || ts.isMethodDeclaration(member)) {
      if (!member.name) continue;
      const methodName = member.name.getText(sourceFile);
      const jsdoc = getJsDoc(member);
      const text = normalizeNodeText(member, sourceFile);
      let group = methodGroups.get(methodName);
      if (!group) {
        group = {
          kind: 'method',
          name: methodName,
          overloads: [],
          order: declarationOrder++,
        };
        methodGroups.set(methodName, group);
        groups.push(group);
      }
      group.overloads.push({ text, jsdoc });
    } else if (ts.isPropertySignature(member) || ts.isPropertyDeclaration(member)) {
      if (!member.name) continue;
      groups.push({
        kind: 'property',
        name: member.name.getText(sourceFile),
        text: normalizeNodeText(member, sourceFile),
        jsdoc: getJsDoc(member),
        typeText: member.type ? member.type.getText(sourceFile) : '',
        isCallback: Boolean(member.type && ts.isFunctionTypeNode(member.type)),
        optional: Boolean(member.questionToken),
        order: declarationOrder++,
      });
    } else if (ts.isConstructorDeclaration(member)) {
      groups.push({
        kind: 'signature',
        name: 'constructor',
        text: normalizeNodeText(member, sourceFile),
        jsdoc: getJsDoc(member),
        order: declarationOrder++,
      });
    } else if (ts.isIndexSignatureDeclaration(member)) {
      groups.push({
        kind: 'index',
        name: '[index]',
        text: normalizeNodeText(member, sourceFile),
        jsdoc: getJsDoc(member),
        order: declarationOrder++,
      });
    } else if (
      ts.isCallSignatureDeclaration(member) ||
      ts.isConstructSignatureDeclaration(member)
    ) {
      groups.push({
        kind: 'signature',
        name: ts.isCallSignatureDeclaration(member) ? 'call' : 'construct',
        text: normalizeNodeText(member, sourceFile),
        jsdoc: getJsDoc(member),
        order: declarationOrder++,
      });
    }
  }

  interfaces.set(name, {
    kind: 'interface',
    name,
    typeParams,
    extends: extendsList,
    groups,
    jsdoc: getJsDoc(node),
    file,
    order: declarationOrder++,
  });
}

function extractTypeAlias(node, sourceFile, file) {
  const name = node.name.getText(sourceFile);
  typeAliases.set(name, {
    kind: 'type',
    name,
    text: normalizeNodeText(node, sourceFile),
    jsdoc: getJsDoc(node),
    file,
    order: declarationOrder++,
  });
}

function extractFunction(node, sourceFile, file) {
  const name = node.name.getText(sourceFile);
  const jsdoc = getJsDoc(node);
  const text = normalizeNodeText(node, sourceFile);
  let group = functions.get(name);
  if (!group) {
    group = {
      kind: 'function',
      name,
      overloads: [],
      file,
      order: declarationOrder++,
    };
    functions.set(name, group);
  }
  group.overloads.push({ text, jsdoc });
}

function extractVariableStatement(node, sourceFile, file) {
  const declarations = node.declarationList.declarations;
  if (declarations.length === 0) return;
  const jsdoc = getJsDoc(node);
  const text = normalizeNodeText(node, sourceFile);
  for (const decl of declarations) {
    if (!ts.isIdentifier(decl.name)) continue;
    const name = decl.name.text;
    if (!variables.has(name)) {
      variables.set(name, {
        kind: 'variable',
        name,
        text:
          declarations.length === 1
            ? text
            : `export declare const ${name}${decl.type ? `: ${decl.type.getText(sourceFile)}` : ''};`,
        jsdoc,
        file,
        order: declarationOrder++,
      });
    }
  }
}

function parseFile(file) {
  const fullPath = join(TYPES_DIR, file);
  const sourceFile = ts.createSourceFile(
    fullPath,
    readFileSync(fullPath, 'utf8'),
    ts.ScriptTarget.Latest,
    true
  );

  for (const statement of sourceFile.statements) {
    if (ts.isInterfaceDeclaration(statement) || ts.isClassDeclaration(statement)) {
      if (statement.name && hasModifier(statement, ts.SyntaxKind.ExportKeyword)) {
        extractInterface(statement, sourceFile, file);
      }
    } else if (ts.isTypeAliasDeclaration(statement)) {
      if (hasModifier(statement, ts.SyntaxKind.ExportKeyword)) {
        extractTypeAlias(statement, sourceFile, file);
      }
    } else if (ts.isFunctionDeclaration(statement)) {
      if (hasModifier(statement, ts.SyntaxKind.ExportKeyword)) {
        extractFunction(statement, sourceFile, file);
      }
    } else if (ts.isVariableStatement(statement)) {
      if (hasModifier(statement, ts.SyntaxKind.ExportKeyword)) {
        extractVariableStatement(statement, sourceFile, file);
      }
    } else if (ts.isExportAssignment(statement)) {
      defaultExports.set(file, statement.expression.getText(sourceFile));
    }
  }
}

for (const file of TYPE_FILES) {
  parseFile(file);
}

// ---------------------------------------------------------------------------
// Mapping validation
// ---------------------------------------------------------------------------

const SYMBOL_LOCATION = new Map();

function registerAssignment(page, kind, names, collection) {
  const bucket = 'symbol-' + kind;
  for (const name of names) {
    if (!collection.has(name)) {
      throw new Error(
        `[wiki-api] Page "${page}" maps ${bucket} "${name}", but it was not found in the .d.ts files.`
      );
    }
    const existing = SYMBOL_LOCATION.get(name);
    if (existing) {
      throw new Error(
        `[wiki-api] Symbol "${name}" is mapped to both "${existing.page}" and "${page}".`
      );
    }
    SYMBOL_LOCATION.set(name, { page, kind });
  }
}

for (const [page, assignment] of Object.entries(PAGE_ASSIGNMENTS)) {
  registerAssignment(page, 'interface', assignment.interfaces, interfaces);
  registerAssignment(page, 'type', assignment.types, typeAliases);
  registerAssignment(page, 'function', assignment.functions, functions);
  registerAssignment(page, 'variable', assignment.variables, variables);
}

const unmapped = [];
for (const [name] of interfaces) {
  if (!SYMBOL_LOCATION.has(name)) unmapped.push(`interface ${name}`);
}
for (const [name] of typeAliases) {
  if (!SYMBOL_LOCATION.has(name)) unmapped.push(`type ${name}`);
}
for (const [name] of functions) {
  if (!SYMBOL_LOCATION.has(name)) unmapped.push(`function ${name}`);
}
for (const [name] of variables) {
  if (!SYMBOL_LOCATION.has(name)) unmapped.push(`variable ${name}`);
}

if (unmapped.length > 0) {
  throw new Error(
    `[wiki-api] Exported declarations are not mapped to any wiki page:\n  - ${unmapped.join('\n  - ')}`
  );
}

for (const [page, names] of Object.entries(EXTRA_INTERFACE_RENDER)) {
  if (!PAGE_ASSIGNMENTS[page]) {
    throw new Error(`[wiki-api] Extra render page "${page}" does not exist.`);
  }
  for (const name of names) {
    const loc = SYMBOL_LOCATION.get(name);
    if (!loc || loc.kind !== 'interface') {
      throw new Error(`[wiki-api] Extra render interface "${name}" does not exist.`);
    }
  }
}

function getInterfaceLocation(name) {
  const base = name.split('<')[0].trim();
  const loc = SYMBOL_LOCATION.get(base);
  if (!loc || loc.kind !== 'interface') return null;
  return { page: loc.page, anchor: `class-${slug(base)}` };
}

// ---------------------------------------------------------------------------
// Markdown helpers
// ---------------------------------------------------------------------------

function slug(value) {
  return String(value)
    .toLowerCase()
    .replace(/[^a-z0-9_]+/g, '-')
    .replace(/^-+|-+$/g, '');
}

function escapeProse(text) {
  return String(text)
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/\{\{/g, '&#123;&#123;')
    .replace(/\}\}/g, '&#125;&#125;');
}

function summarizeDoc(doc) {
  if (!doc) return '';
  return doc.replace(/\s+/g, ' ').trim();
}

function tableCell(text) {
  return escapeProse(text).replace(/\|/g, '\\|').replace(/\r?\n/g, ' ');
}

function codeBlock(content, language = 'ts') {
  const fence = '```';
  return `${fence}${language}\n${content.replace(/\s+$/, '')}\n${fence}`;
}

function jsdocComment(doc, indent = '') {
  if (!doc) return '';
  const safe = doc.replace(/\*\//g, '* /');
  const lines = safe
    .split(/\r?\n/)
    .map((line) => line.trim())
    .filter((line) => line.length > 0);
  if (lines.length === 0) return '';
  if (lines.length === 1) return `${indent}/** ${lines[0]} */`;
  return [
    `${indent}/**`,
    ...lines.map((line) => `${indent} * ${line}`),
    `${indent} */`,
  ].join('\n');
}

function anchorTag(anchors, id) {
  if (anchors.has(id)) {
    throw new Error(`[wiki-api] Duplicate anchor "${id}".`);
  }
  anchors.add(id);
  return `<a id="${id}"></a>`;
}

function formatExtends(info) {
  if (info.extends.length === 0) return '—';
  return info.extends
    .map((ext) => {
      const base = ext.split('<')[0].trim();
      const loc = getInterfaceLocation(base);
      if (loc) {
        return `[\`${ext}\`](/api/${loc.page}#${loc.anchor})`;
      }
      return `\`${ext}\``;
    })
    .join(', ');
}

function renderInterfaceCode(info) {
  const headerBase = `export interface ${info.name}${info.typeParams}${
    info.extends.length > 0 ? ` extends ${info.extends.join(', ')}` : ''
  }`;

  if (info.groups.length === 0) {
    return codeBlock(`${headerBase} {}`, 'ts');
  }

  const lines = [`${headerBase} {`];
  for (const group of info.groups) {
    if (group.kind === 'method') {
      for (const overload of group.overloads) {
        if (overload.jsdoc) lines.push(jsdocComment(overload.jsdoc, '  '));
        lines.push(indentLines(overload.text, '  '));
      }
    } else {
      if (group.jsdoc) lines.push(jsdocComment(group.jsdoc, '  '));
      lines.push(indentLines(group.text, '  '));
    }
  }
  lines.push('}');
  return codeBlock(lines.join('\n'), 'ts');
}

function renderInterfaceSection(info, anchors) {
  const lines = [];
  lines.push(anchorTag(anchors, `class-${slug(info.name)}`));
  lines.push(`### \`${info.name}\``);
  lines.push('');
  lines.push(`**Extends:** ${formatExtends(info)}`);
  if (info.jsdoc) {
    lines.push('');
    lines.push(escapeProse(summarizeDoc(info.jsdoc)));
  }
  lines.push('');
  lines.push(renderInterfaceCode(info));
  return lines.join('\n');
}

function renderMethodGroup(group, anchors) {
  const lines = [];
  lines.push(anchorTag(anchors, `fn-${slug(group.name)}`));
  lines.push(`### \`${group.name}\``);
  lines.push('');
  const codeLines = [];
  for (const overload of group.overloads) {
    if (overload.jsdoc) codeLines.push(jsdocComment(overload.jsdoc));
    codeLines.push(overload.text);
  }
  lines.push(codeBlock(codeLines.join('\n'), 'ts'));
  return lines.join('\n');
}

function methodSummaryRows(groups) {
  return groups.map((group) => {
    const doc =
      group.overloads.map((o) => o.jsdoc).find(Boolean) ||
      group.jsdoc ||
      '';
    return `| [\`${group.name}\`](#fn-${slug(group.name)}) | ${group.overloads.length} | ${
      doc ? tableCell(summarizeDoc(doc)) : '—'
    } |`;
  });
}

function renderTypeAlias(alias, anchors) {
  const lines = [];
  lines.push(anchorTag(anchors, `type-${slug(alias.name)}`));
  lines.push(`### \`${alias.name}\``);
  lines.push('');
  const codeLines = [];
  if (alias.jsdoc) codeLines.push(jsdocComment(alias.jsdoc));
  codeLines.push(alias.text);
  lines.push(codeBlock(codeLines.join('\n'), 'ts'));
  return lines.join('\n');
}

function renderTopLevelExports(page, anchors) {
  const assignment = PAGE_ASSIGNMENTS[page];
  const fnItems = assignment.functions
    .map((name) => functions.get(name))
    .filter(Boolean)
    .sort((a, b) => a.order - b.order);
  const varItems = assignment.variables
    .map((name) => variables.get(name))
    .filter(Boolean)
    .sort((a, b) => a.order - b.order);

  if (fnItems.length === 0 && varItems.length === 0) return '';

  const lines = [];
  lines.push('## Top-Level Exports');
  lines.push('');
  lines.push('| Export | Kind |');
  lines.push('| --- | --- |');
  for (const fn of fnItems) {
    lines.push(`| [\`${fn.name}\`](#export-${slug(fn.name)}) | function |`);
  }
  for (const variable of varItems) {
    lines.push(`| [\`${variable.name}\`](#export-${slug(variable.name)}) | constant |`);
  }
  lines.push('');

  for (const fn of fnItems) {
    lines.push(anchorTag(anchors, `export-${slug(fn.name)}`));
    lines.push(`### \`${fn.name}\``);
    lines.push('');
    const codeLines = [];
    for (const overload of fn.overloads) {
      if (overload.jsdoc) codeLines.push(jsdocComment(overload.jsdoc));
      codeLines.push(overload.text);
    }
    lines.push(codeBlock(codeLines.join('\n'), 'ts'));
    lines.push('');
  }

  for (const variable of varItems) {
    lines.push(anchorTag(anchors, `export-${slug(variable.name)}`));
    lines.push(`### \`${variable.name}\``);
    lines.push('');
    const codeLines = [];
    if (variable.jsdoc) codeLines.push(jsdocComment(variable.jsdoc));
    codeLines.push(variable.text);
    lines.push(codeBlock(codeLines.join('\n'), 'ts'));
    lines.push('');
  }

  return lines.join('\n').replace(/\n+$/, '');
}

// ---------------------------------------------------------------------------
// Page builders
// ---------------------------------------------------------------------------

function buildModulePage(page) {
  const meta = MODULE_META[page];
  const assignment = PAGE_ASSIGNMENTS[page];
  const anchors = new Set();
  const lines = [];

  lines.push('---');
  lines.push(`title: ${meta.title}`);
  lines.push('---');
  lines.push('');
  lines.push(`# ${meta.heading || meta.title}`);
  lines.push('');
  lines.push(meta.description);
  lines.push('');
  if (meta.moduleInterface) {
    lines.push(`Module interface: \`${meta.moduleInterface}\`.`);
    lines.push('');
  }
  if (meta.importPath) {
    lines.push(`Import from \`${meta.importPath}\`.`);
    lines.push('');
  }
  if (meta.defaultExport) {
    lines.push(`Default export: \`${meta.defaultExport}\`.`);
    lines.push('');
  }

  lines.push('## Usage');
  lines.push('');
  lines.push(codeBlock(meta.snippet, 'ts'));
  lines.push('');

  const moduleInfo = meta.moduleInterface
    ? interfaces.get(meta.moduleInterface)
    : null;
  const methodGroups = moduleInfo
    ? moduleInfo.groups.filter((g) => g.kind === 'method')
    : [];
  const propertyGroups = moduleInfo
    ? moduleInfo.groups.filter((g) => g.kind !== 'method')
    : [];

  if (methodGroups.length > 0) {
    lines.push('## Quick Reference');
    lines.push('');
    lines.push('| Function | Overloads | Description |');
    lines.push('| --- | --- | --- |');
    lines.push(...methodSummaryRows(methodGroups));
    lines.push('');
    lines.push('## Functions');
    lines.push('');
    for (const group of methodGroups) {
      lines.push(renderMethodGroup(group, anchors));
      lines.push('');
    }
  }

  if (propertyGroups.length > 0) {
    lines.push('## Properties');
    lines.push('');
    lines.push(
      `Properties exposed on the module interface \`${meta.moduleInterface}\`:`
    );
    lines.push('');
    const codeLines = [];
    for (const group of propertyGroups) {
      if (group.kind === 'method') continue;
      if (group.jsdoc) codeLines.push(jsdocComment(group.jsdoc));
      codeLines.push(group.text);
    }
    lines.push(codeBlock(codeLines.join('\n'), 'ts'));
    lines.push('');
  }

  const classInfos = [];
  const seenClassNames = new Set();
  for (const name of assignment.interfaces) {
    if (name === meta.moduleInterface) continue;
    const info = interfaces.get(name);
    if (info && !seenClassNames.has(name)) {
      seenClassNames.add(name);
      classInfos.push(info);
    }
  }
  for (const name of EXTRA_INTERFACE_RENDER[page] || []) {
    const info = interfaces.get(name);
    if (info && !seenClassNames.has(name)) {
      seenClassNames.add(name);
      classInfos.push(info);
    }
  }
  classInfos.sort((a, b) => a.order - b.order);

  lines.push('## Types & Classes');
  lines.push('');
  if (classInfos.length === 0) {
    lines.push(
      `This module has no additional object classes; all methods are exposed directly on the \`${meta.moduleInterface}\` module interface.`
    );
    lines.push('');
  } else {
    lines.push('| Interface | Extends | Members |');
    lines.push('| --- | --- | --- |');
    for (const info of classInfos) {
      const methodCount = info.groups.filter((g) => g.kind === 'method').length;
      const propertyCount = info.groups.filter((g) => g.kind !== 'method').length;
      const extendsCell =
        info.extends.length > 0
          ? info.extends.map((e) => `\`${e}\``).join(', ')
          : '—';
      lines.push(
        `| [\`${info.name}\`](#class-${slug(info.name)}) | ${tableCell(extendsCell)} | ${methodCount} methods, ${propertyCount} properties |`
      );
    }
    lines.push('');
    for (const info of classInfos) {
      lines.push(renderInterfaceSection(info, anchors));
      lines.push('');
    }
  }

  const typeInfos = assignment.types
    .map((name) => typeAliases.get(name))
    .filter(Boolean)
    .sort((a, b) => a.order - b.order);

  lines.push('## Enums & Type Aliases');
  lines.push('');
  if (typeInfos.length === 0) {
    lines.push('This module exports no type aliases.');
    lines.push('');
  } else {
    for (const alias of typeInfos) {
      lines.push(renderTypeAlias(alias, anchors));
      lines.push('');
    }
  }

  const exportsSection = renderTopLevelExports(page, anchors);
  if (exportsSection) {
    lines.push(exportsSection);
    lines.push('');
  }

  return {
    content: lines.join('\n').replace(/\n{3,}/g, '\n\n').replace(/\n+$/, '') + '\n',
    anchors,
  };
}

function buildLovePage() {
  const anchors = new Set();
  const meta = MODULE_META.love;
  const lines = [];

  lines.push('---');
  lines.push(`title: ${meta.title}`);
  lines.push('---');
  lines.push('');
  lines.push(`# ${meta.heading}`);
  lines.push('');
  lines.push(meta.description);
  lines.push('');
  lines.push(
    'The default export of `@love-js/love` (also available as the bare specifier `love`) is the root `love` object. ' +
      'It exposes version information, module access through `LoveModuleMap`, and the optional game-loop callbacks.'
  );
  lines.push('');
  lines.push('Re-exports: `socket` is documented in [`love/socket`](/api/socket), and `utf8` in [`love/utf8`](/api/utf8).');
  lines.push('');

  lines.push('## Usage');
  lines.push('');
  lines.push(codeBlock(meta.snippet, 'ts'));
  lines.push('');

  const loveInfo = interfaces.get('Love');
  const methodGroups = loveInfo.groups.filter((g) => g.kind === 'method');
  const callbackGroups = loveInfo.groups.filter(
    (g) => g.kind === 'property' && g.isCallback
  );
  const rootPropertyGroups = loveInfo.groups.filter(
    (g) => g.kind !== 'method' && !(g.kind === 'property' && g.isCallback)
  );

  lines.push(anchorTag(anchors, 'class-love'));
  lines.push('## Root Interface');
  lines.push('');
  lines.push('| Method | Overloads | Description |');
  lines.push('| --- | --- | --- |');
  lines.push(...methodSummaryRows(methodGroups));
  lines.push('');

  lines.push('### Properties');
  lines.push('');
  const propertyLines = [];
  for (const group of rootPropertyGroups) {
    if (group.jsdoc) propertyLines.push(jsdocComment(group.jsdoc));
    propertyLines.push(group.text);
  }
  lines.push(codeBlock(propertyLines.join('\n'), 'ts'));
  lines.push('');

  lines.push('### Methods');
  lines.push('');
  for (const group of methodGroups) {
    lines.push(renderMethodGroup(group, anchors));
    lines.push('');
  }

  lines.push('### Game Callbacks');
  lines.push('');
  lines.push(
    'Assign any of these optional callbacks on the root `love` object to receive game-loop and input events.'
  );
  lines.push('');
  const callbackLines = [];
  for (const group of callbackGroups) {
    if (group.jsdoc) callbackLines.push(jsdocComment(group.jsdoc));
    callbackLines.push(group.text);
  }
  lines.push(codeBlock(callbackLines.join('\n'), 'ts'));
  lines.push('');

  lines.push('## Configuration Types');
  lines.push('');
  for (const name of ['LoveConfig', 'LoveWindowConfig', 'LoveModulesConfig', 'LoveModuleMap']) {
    lines.push(renderInterfaceSection(interfaces.get(name), anchors));
    lines.push('');
  }

  lines.push('## Base Object & Data Types');
  lines.push('');
  lines.push(
    'These base interfaces are shared by wrapper objects across LÖVE modules. Module-specific data subtypes are also documented on their module pages.'
  );
  lines.push('');
  const baseNames = [
    'LoveObject',
    'LoveData',
    ...(EXTRA_INTERFACE_RENDER.love || []),
  ];
  for (const name of baseNames) {
    lines.push(renderInterfaceSection(interfaces.get(name), anchors));
    lines.push('');
  }

  lines.push('## Type Aliases');
  lines.push('');
  const typeInfos = PAGE_ASSIGNMENTS.love.types
    .map((name) => typeAliases.get(name))
    .filter(Boolean)
    .sort((a, b) => a.order - b.order);
  for (const alias of typeInfos) {
    lines.push(renderTypeAlias(alias, anchors));
    lines.push('');
  }

  const exportsSection = renderTopLevelExports('love', anchors);
  if (exportsSection) {
    lines.push(exportsSection);
    lines.push('');
  }
  lines.push('The default export is `love` (`declare const love: Love`).');
  lines.push('');

  return {
    content: lines.join('\n').replace(/\n{3,}/g, '\n\n').replace(/\n+$/, '') + '\n',
    anchors,
  };
}

function buildInheritanceTree() {
  const children = new Map();
  for (const info of interfaces.values()) {
    for (const ext of info.extends) {
      const base = ext.split('<')[0].trim();
      if (!interfaces.has(base)) continue;
      if (!children.has(base)) children.set(base, []);
      children.get(base).push(info);
    }
  }
  for (const list of children.values()) {
    list.sort((a, b) => a.name.localeCompare(b.name));
  }

  const lines = [];
  function renderNode(info, depth, visited) {
    const loc = getInterfaceLocation(info.name);
    const label = loc
      ? `[\`${info.name}\`](/api/${loc.page}#${loc.anchor})`
      : `\`${info.name}\``;
    lines.push(`${'  '.repeat(depth)}- ${label}`);
    if (visited.has(info.name)) return;
    visited.add(info.name);
    for (const child of children.get(info.name) || []) {
      renderNode(child, depth + 1, visited);
    }
  }

  const root = interfaces.get('LoveObject');
  if (root) {
    renderNode(root, 0, new Set());
  }

  // Guard against any object-like interfaces that don't extend LoveObject.
  const visitedNames = new Set();
  // Recompute the names present in the tree above without re-walking.
  for (const info of interfaces.values()) {
    let cursor = info;
    let guard = 0;
    while (cursor && cursor.extends.length > 0 && guard < 20) {
      const base = cursor.extends[0].split('<')[0].trim();
      cursor = interfaces.get(base);
      guard++;
    }
    if (cursor && cursor.name === 'LoveObject') {
      visitedNames.add(info.name);
    }
  }

  return lines.join('\n');
}

function buildIndexPage() {
  const lines = [];
  lines.push('---');
  lines.push('title: API Reference');
  lines.push('---');
  lines.push('');
  lines.push('# API Reference');
  lines.push('');
  lines.push(
    'Complete TypeScript API reference for love-js, covering the LÖVE 11.5 modules and the bundled compatibility/network modules. ' +
      'All declarations are generated from the `.d.ts` files in `packages/love/types/`.'
  );
  lines.push('');

  lines.push('## Installation & Imports');
  lines.push('');
  lines.push('```ts');
  lines.push('import love from "@love-js/love";');
  lines.push('');
  lines.push('// Compatibility & networking subpaths:');
  lines.push('import enet from "@love-js/love/enet";');
  lines.push('import socket from "@love-js/love/socket";');
  lines.push('import utf8 from "@love-js/love/utf8";');
  lines.push('```');
  lines.push('');

  lines.push('## Quick Example');
  lines.push('');
  lines.push('```ts');
  lines.push('import love from "@love-js/love";');
  lines.push('');
  lines.push('love.load = () => {');
  lines.push('  console.log(`LÖVE ${love._version}`);');
  lines.push('};');
  lines.push('');
  lines.push('love.draw = () => {');
  lines.push('  love.graphics.clear(0.08, 0.09, 0.12);');
  lines.push('  love.graphics.print("Hello from love-js!", 40, 40);');
  lines.push('};');
  lines.push('```');
  lines.push('');

  lines.push('## Root & Configuration');
  lines.push('');
  lines.push('| Module | Description |');
  lines.push('| --- | --- |');
  lines.push(
    `| [\`love\`](/api/love) | ${tableCell(MODULE_META.love.description)} |`
  );
  lines.push('');

  lines.push('## Core Modules');
  lines.push('');
  lines.push(
    'All 19 core LÖVE 11.5 modules are available as properties of the default `love` export.'
  );
  lines.push('');
  lines.push('| Module | Access | Description |');
  lines.push('| --- | --- | --- |');
  for (const name of [...CORE_MODULES].sort()) {
    lines.push(
      `| [\`love.${name}\`](/api/${name}) | \`love.${name}\` | ${tableCell(
        MODULE_META[name].description
      )} |`
    );
  }
  lines.push('');

  lines.push('## Networking & Compat');
  lines.push('');
  lines.push('| Module | Import | Description |');
  lines.push('| --- | --- | --- |');
  for (const name of EXTRA_MODULES) {
    const meta = MODULE_META[name];
    lines.push(
      `| [\`love/${name}\`](/api/${name}) | \`${meta.importPath}\` | ${tableCell(
        meta.description
      )} |`
    );
  }
  lines.push('');

  lines.push('## Object Class Inheritance');
  lines.push('');
  lines.push(
    'Wrapper objects derive from `LoveObject` (and data objects from `LoveData`, which itself extends `LoveObject`). ' +
      'The tree below shows every wrapper interface and its inheritance chain:'
  );
  lines.push('');
  lines.push(buildInheritanceTree());
  lines.push('');

  return {
    content: lines.join('\n').replace(/\n+$/, '') + '\n',
    anchors: new Set(),
  };
}

// ---------------------------------------------------------------------------
// Generate all pages
// ---------------------------------------------------------------------------

const generated = new Map();

generated.set('index', buildIndexPage());
generated.set('love', buildLovePage());
for (const page of CORE_MODULES) {
  generated.set(page, buildModulePage(page));
}
for (const page of EXTRA_MODULES) {
  generated.set(page, buildModulePage(page));
}

// ---------------------------------------------------------------------------
// Safety validation: links, duplicate anchors, Vue-breaking markup
// ---------------------------------------------------------------------------

function stripCodeForVueCheck(markdown) {
  return markdown
    .replace(/```[\s\S]*?```/g, '')
    .replace(/`[^`\n]*`/g, '')
    .replace(/<a id="[^"]+"><\/a>/g, '');
}

for (const [page, { content }] of generated) {
  const stripped = stripCodeForVueCheck(content);
  const problematic = stripped.match(/[<>]|\{\{|\}\}/);
  if (problematic) {
    const index = problematic.index ?? 0;
    const context = stripped.slice(Math.max(0, index - 60), index + 80);
    throw new Error(
      `[wiki-api] Unsafe raw "<", ">", or "{{ }}" outside code in ${page}.md near:\n${context}`
    );
  }
}

for (const [page, { content }] of generated) {
  const linkRegex = /\[[^\]]*\]\(([^)\s]+)\)/g;
  let match;
  while ((match = linkRegex.exec(content)) !== null) {
    const rawHref = match[1];
    if (/^(https?:|mailto:)/.test(rawHref)) continue;

    if (rawHref.startsWith('#')) {
      const anchor = rawHref.slice(1);
      if (!generated.get(page).anchors.has(anchor)) {
        throw new Error(
          `[wiki-api] Broken same-page anchor link "${rawHref}" in ${page}.md`
        );
      }
      continue;
    }

    if (!rawHref.startsWith('/api/')) {
      throw new Error(
        `[wiki-api] Unexpected internal link "${rawHref}" in ${page}.md`
      );
    }

    const [pathPart, anchorPart] = rawHref.split('#');
    const targetPage =
      pathPart === '/api/' || pathPart === '/api'
        ? 'index'
        : pathPart.replace(/^\/api\//, '').replace(/\/$/, '');
    const target = generated.get(targetPage);
    if (!target) {
      throw new Error(
        `[wiki-api] Broken internal link "${rawHref}" in ${page}.md (no generated page "${targetPage}")`
      );
    }
    if (anchorPart && !target.anchors.has(anchorPart)) {
      throw new Error(
        `[wiki-api] Broken cross-page anchor link "${rawHref}" in ${page}.md`
      );
    }
  }
}

// ---------------------------------------------------------------------------
// Write files
// ---------------------------------------------------------------------------

await mkdir(API_DIR, { recursive: true });

for (const [page, { content }] of generated) {
  const filename = page === 'index' ? 'index.md' : `${page}.md`;
  await writeFile(join(API_DIR, filename), content, 'utf8');
}

const sidebar = [
  {
    text: 'Overview',
    items: [
      { text: 'API Index', link: '/api/' },
      { text: 'love (Root & Config)', link: '/api/love' },
    ],
  },
  {
    text: 'Core Modules',
    items: [...CORE_MODULES]
      .sort()
      .map((name) => ({ text: `love.${name}`, link: `/api/${name}` })),
  },
  {
    text: 'Networking & Compat',
    items: EXTRA_MODULES.map((name) => ({
      text: `love/${name}`,
      link: `/api/${name}`,
    })),
  },
];

await mkdir(dirname(SIDEBAR_PATH), { recursive: true });
await writeFile(SIDEBAR_PATH, `${JSON.stringify(sidebar, null, 2)}\n`, 'utf8');

console.log(
  `[wiki-api] Generated ${generated.size} API pages in ${API_DIR}`
);
console.log(
  `[wiki-api] Interfaces: ${interfaces.size}, type aliases: ${typeAliases.size}, functions: ${functions.size}, constants: ${variables.size}`
);
console.log(`[wiki-api] Wrote sidebar: ${SIDEBAR_PATH}`);
