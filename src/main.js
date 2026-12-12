import * as THREE from "three";
import { OrbitControls } from "three/examples/jsm/controls/OrbitControls.js";
import { buildPuzzle } from "./core/build.js";
import { cleanPlane } from "./core/shape.js";
import { makePuzzleFile, colorForFace } from "./core/exporter.js";
import {
  average,
  add,
  subtract,
  scale,
  cross,
  dot,
  length,
  normalize,
  samePoint,
} from "./core/vector.js";
import {
  cubeShape,
  cubeCuts,
  skewbCuts,
  tetrahedronShape,
  pyraminxCuts,
  octahedronShape,
  dodecahedronShape,
  dodecahedronCuts,
} from "./core/presets.js";

const presets = [
  { name: "Cube 2x2x2", shape: cubeShape(), cuts: cubeCuts(2) },
  { name: "Cube 3x3x3", shape: cubeShape(), cuts: cubeCuts(3) },
  { name: "Cube 4x4x4", shape: cubeShape(), cuts: cubeCuts(4) },
  { name: "Skewb", shape: cubeShape(), cuts: skewbCuts() },
  { name: "Pyraminx", shape: tetrahedronShape(), cuts: pyraminxCuts() },
  { name: "Megaminx", shape: dodecahedronShape(), cuts: dodecahedronCuts(0.75) },
  { name: "Octahedron (no cuts yet)", shape: octahedronShape(), cuts: [] },
  { name: "Empty box (no cuts yet)", shape: cubeShape(), cuts: [] },
];

const presetSelect = document.getElementById("presetSelect");
const shapeRows = document.getElementById("shapeRows");
const cutRows = document.getElementById("cutRows");
const faceSelect = document.getElementById("faceSelect");
const sameKindBox = document.getElementById("sameKindBox");
const depthSlider = document.getElementById("depthSlider");
const depthLabel = document.getElementById("depthLabel");
const layerCount = document.getElementById("layerCount");
const editor = document.getElementById("editor");
const labelSelect = document.getElementById("labelSelect");
const statusBox = document.getElementById("status");
const moveList = document.getElementById("moveList");
const rejectedList = document.getElementById("rejectedList");
const viewBox = document.getElementById("view");
const palette = document.getElementById("palette");
const countsBox = document.getElementById("counts");
const solveButton = document.getElementById("solveButton");
const engineNote = document.getElementById("engineNote");
const solveStatus = document.getElementById("solveStatus");
const player = document.getElementById("player");
const playButton = document.getElementById("playButton");
const backButton = document.getElementById("backButton");
const forwardButton = document.getElementById("forwardButton");
const restartButton = document.getElementById("restartButton");
const endButton = document.getElementById("endButton");
const scrubber = document.getElementById("scrubber");
const progressLabel = document.getElementById("progressLabel");
const speedSlider = document.getElementById("speedSlider");
const copyMovesButton = document.getElementById("copyMovesButton");
const moveChips = document.getElementById("moveChips");
const engineResponse = document.getElementById("engineResponse");

const scene = new THREE.Scene();
scene.background = new THREE.Color(0x1b1d22);
const camera = new THREE.PerspectiveCamera(45, 1, 0.1, 200);
camera.position.set(4, 3.5, 6);
const renderer = new THREE.WebGLRenderer({ antialias: true });
viewBox.appendChild(renderer.domElement);
const controls = new OrbitControls(camera, renderer.domElement);

let puzzleGroup = new THREE.Group();
scene.add(puzzleGroup);

let shapePlanes = [];
let cutPlanes = [];
let currentPuzzle = null;
let puzzleFile = null;
let states = { initial: [], goal: [] };
let view = "initial";
let selectedToken = 0;
let labelSprites = [];
let stickerMeshes = [];
let bodyMeshes = [];
let isTurning = false;
let buildTimer = null;
let fitAfterBuild = false;
let puzzleName = "custom puzzle";

function resizeView() {
  const width = viewBox.clientWidth;
  const height = viewBox.clientHeight;
  renderer.setSize(width, height);
  camera.aspect = width / height;
  camera.updateProjectionMatrix();
}

function drawLoop() {
  controls.update();
  renderer.render(scene, camera);
  requestAnimationFrame(drawLoop);
}

function copyPlanes(planes) {
  const result = [];
  for (const plane of planes) {
    result.push({ normal: plane.normal.slice(), offset: plane.offset });
  }
  return result;
}

function readNumber(input, fallback) {
  const number = parseFloat(input.value);
  if (isNaN(number)) {
    return fallback;
  }
  return number;
}

function findShapeCenter() {
  return average(currentPuzzle.shapeVertices);
}

function fitCamera() {
  const center = findShapeCenter();
  let radius = 0.5;
  for (const vertex of currentPuzzle.shapeVertices) {
    const distance = length(subtract(vertex, center));
    if (distance > radius) {
      radius = distance;
    }
  }
  const direction = normalize([0.5, 0.45, 0.75]);
  const position = add(center, scale(direction, radius * 4));
  controls.target.set(center[0], center[1], center[2]);
  camera.position.set(position[0], position[1], position[2]);
}

function makePolygonMesh(points, color) {
  const positions = [];
  for (let i = 1; i < points.length - 1; i++) {
    positions.push(...points[0], ...points[i], ...points[i + 1]);
  }
  const geometry = new THREE.BufferGeometry();
  geometry.setAttribute("position", new THREE.Float32BufferAttribute(positions, 3));
  const material = new THREE.MeshBasicMaterial({ color: color, side: THREE.DoubleSide });
  return new THREE.Mesh(geometry, material);
}

function findOutwardNormal(points, shapeCenter) {
  const center = average(points);
  let normal = normalize(cross(subtract(points[1], points[0]), subtract(points[2], points[0])));
  if (dot(normal, subtract(center, shapeCenter)) < 0) {
    normal = scale(normal, -1);
  }
  return normal;
}

function makeStickerPoints(points, shapeCenter) {
  const center = average(points);
  const normal = findOutwardNormal(points, shapeCenter);
  const result = [];
  for (const point of points) {
    const shrunk = add(center, scale(subtract(point, center), 0.88));
    result.push(add(shrunk, scale(normal, 0.004)));
  }
  return result;
}

function clearScene() {
  scene.remove(puzzleGroup);
  puzzleGroup.traverse((item) => {
    if (item.geometry) {
      item.geometry.dispose();
    }
    if (item.material) {
      if (item.material.map) {
        item.material.map.dispose();
      }
      item.material.dispose();
    }
  });
  puzzleGroup = new THREE.Group();
  scene.add(puzzleGroup);
}

function colorOfToken(tokenId) {
  for (const token of puzzleFile.tokens) {
    if (token.id === tokenId) {
      return token.appearance.color;
    }
  }
  return "#888888";
}

function textOfToken(tokenId) {
  for (const token of puzzleFile.tokens) {
    if (token.id === tokenId && token.appearance.text !== undefined) {
      return token.appearance.text;
    }
  }
  return "";
}

function drawLabel(sprite, text) {
  const canvas = sprite.userData.canvas;
  const context = canvas.getContext("2d");
  context.clearRect(0, 0, 64, 64);
  if (text.length > 2) {
    context.font = "bold 28px sans-serif";
  } else {
    context.font = "bold 40px sans-serif";
  }
  context.textAlign = "center";
  context.textBaseline = "middle";
  context.lineWidth = 6;
  context.strokeStyle = "#000000";
  context.strokeText(text, 32, 32);
  context.fillStyle = "#ffffff";
  context.fillText(text, 32, 32);
  sprite.material.map.needsUpdate = true;
}

function makeLabelSprite(points, shapeCenter) {
  const center = average(points);
  const normal = findOutwardNormal(points, shapeCenter);
  let total = 0;
  for (const point of points) {
    total += length(subtract(point, center));
  }
  const size = (total / points.length) * 1.1;
  const canvas = document.createElement("canvas");
  canvas.width = 64;
  canvas.height = 64;
  const texture = new THREE.CanvasTexture(canvas);
  const material = new THREE.MeshBasicMaterial({ map: texture, transparent: true, depthWrite: false });
  const label = new THREE.Mesh(new THREE.PlaneGeometry(size, size), material);
  label.userData.canvas = canvas;

  let up = [0, 1, 0];
  if (Math.abs(dot(normal, up)) > 0.9) {
    up = [0, 0, 1];
  }
  const right = normalize(cross(up, normal));
  const trueUp = cross(normal, right);
  const basis = new THREE.Matrix4().makeBasis(
    new THREE.Vector3(right[0], right[1], right[2]),
    new THREE.Vector3(trueUp[0], trueUp[1], trueUp[2]),
    new THREE.Vector3(normal[0], normal[1], normal[2])
  );
  label.quaternion.setFromRotationMatrix(basis);
  const position = add(center, scale(normal, 0.008));
  label.position.set(position[0], position[1], position[2]);
  return label;
}

function textColorFor(cssColor) {
  const color = new THREE.Color(cssColor);
  const brightness = 0.299 * color.r + 0.587 * color.g + 0.114 * color.b;
  if (brightness > 0.6) {
    return "#000000";
  }
  return "#ffffff";
}

function countTokens(list) {
  const counts = {};
  for (const tokenId of list) {
    counts[tokenId] = (counts[tokenId] || 0) + 1;
  }
  return counts;
}

function showPalette() {
  palette.innerHTML = "";
  const used = countTokens(states[view]);
  const needed = countTokens(puzzleFile.solved);
  let everythingMatches = true;
  let problem = "";
  for (const token of puzzleFile.tokens) {
    const usedCount = used[token.id] || 0;
    const neededCount = needed[token.id] || 0;
    const chip = document.createElement("button");
    chip.className = "chip";
    if (token.id === selectedToken) {
      chip.className += " selected";
    }
    if (usedCount !== neededCount) {
      chip.className += " bad";
      everythingMatches = false;
      if (problem === "") {
        problem = token.label + " is used " + usedCount + " times but needs " + neededCount;
      }
    }
    chip.style.background = token.appearance.color;
    chip.style.color = textColorFor(token.appearance.color);
    if (token.appearance.text !== undefined) {
      chip.textContent = token.appearance.text;
    } else {
      chip.textContent = usedCount + "/" + neededCount;
    }
    chip.title = token.label + ": used " + usedCount + ", needs " + neededCount;
    chip.addEventListener("click", () => {
      selectedToken = token.id;
      showPalette();
    });
    palette.appendChild(chip);
  }
  if (everythingMatches) {
    countsBox.className = "message";
    countsBox.textContent = "Every color or number is used the right number of times.";
  } else {
    countsBox.className = "message error";
    countsBox.textContent = problem;
  }
}

function paintStickers() {
  const shown = states[view];
  for (let slot = 0; slot < shown.length; slot++) {
    stickerMeshes[slot].material.color.set(colorOfToken(shown[slot]));
    if (labelSprites.length > 0) {
      drawLabel(labelSprites[slot], textOfToken(shown[slot]));
    }
  }
  showPalette();
}

function drawPuzzle() {
  clearScene();
  stickerMeshes = [];
  bodyMeshes = [];
  labelSprites = [];
  const shapeCenter = findShapeCenter();
  const showNumbers = puzzleFile.tokens[0].appearance.text !== undefined;
  for (const polygons of puzzleFile.geometry.piece_polygons) {
    const body = new THREE.Group();
    for (const polygon of polygons) {
      body.add(makePolygonMesh(polygon, 0x111111));
    }
    bodyMeshes.push(body);
    puzzleGroup.add(body);
  }
  for (const polygon of puzzleFile.geometry.sticker_polygons) {
    const mesh = makePolygonMesh(makeStickerPoints(polygon, shapeCenter), 0xffffff);
    stickerMeshes.push(mesh);
    puzzleGroup.add(mesh);
    if (showNumbers) {
      const sprite = makeLabelSprite(polygon, shapeCenter);
      labelSprites.push(sprite);
      puzzleGroup.add(sprite);
    }
  }
  paintStickers();
}

function invertPermutation(perm) {
  const result = [];
  for (let i = 0; i < perm.length; i++) {
    result.push(0);
  }
  for (let i = 0; i < perm.length; i++) {
    result[perm[i]] = i;
  }
  return result;
}

function applyPermutation(oldState, perm) {
  const newState = oldState.slice();
  for (let i = 0; i < oldState.length; i++) {
    newState[perm[i]] = oldState[i];
  }
  return newState;
}

function findMovingPieces(perm) {
  const moving = [];
  for (let p = 0; p < puzzleFile.pieces.length; p++) {
    for (const slot of puzzleFile.pieces[p]) {
      if (perm[slot] !== slot) {
        moving.push(p);
        break;
      }
    }
  }
  return moving;
}

function getTurn(name, backwards) {
  const axisInfo = puzzleFile.geometry.move_axes[name];
  let perm = puzzleFile.moves[name].perm;
  let angle = (axisInfo.angle_deg * Math.PI) / 180;
  if (backwards) {
    perm = invertPermutation(perm);
    angle = -angle;
  }
  return { perm: perm, angle: angle, axis: axisInfo.axis, center: axisInfo.center };
}

function turnNow(name, backwards) {
  const turn = getTurn(name, backwards);
  states[view] = applyPermutation(states[view], turn.perm);
}

function repeatPermutation(perm, units) {
  let result = perm;
  for (let i = 1; i < units; i++) {
    const next = [];
    for (let k = 0; k < perm.length; k++) {
      next.push(perm[result[k]]);
    }
    result = next;
  }
  return result;
}

function turnWithAnimation(name, backwards, options) {
  const settings = options || {};
  if (isTurning) {
    return;
  }
  if (!settings.fromPlayback) {
    clearSolveResult();
  }
  isTurning = true;
  const units = settings.units || 1;
  const turn = getTurn(name, backwards);
  const perm = repeatPermutation(turn.perm, units);
  const angle = turn.angle * units;
  const duration = settings.duration === undefined ? 400 : settings.duration;

  if (duration < 20) {
    states[view] = applyPermutation(states[view], perm);
    paintStickers();
    isTurning = false;
    if (settings.onDone) {
      setTimeout(settings.onDone, 0);
    }
    return;
  }

  const movingPieces = findMovingPieces(perm);
  const pivot = new THREE.Group();
  pivot.position.set(turn.center[0], turn.center[1], turn.center[2]);
  scene.add(pivot);
  const movedMeshes = [];
  for (const p of movingPieces) {
    movedMeshes.push(bodyMeshes[p]);
    for (const slot of puzzleFile.pieces[p]) {
      movedMeshes.push(stickerMeshes[slot]);
      if (labelSprites.length > 0) {
        movedMeshes.push(labelSprites[slot]);
      }
    }
  }
  for (const mesh of movedMeshes) {
    pivot.attach(mesh);
  }
  const axisVector = new THREE.Vector3(turn.axis[0], turn.axis[1], turn.axis[2]);
  const startTime = performance.now();

  function step(now) {
    let fraction = (now - startTime) / duration;
    if (fraction > 1) {
      fraction = 1;
    }
    pivot.setRotationFromAxisAngle(axisVector, angle * fraction);
    if (fraction < 1) {
      requestAnimationFrame(step);
      return;
    }
    pivot.quaternion.identity();
    pivot.updateMatrixWorld(true);
    for (const mesh of movedMeshes) {
      puzzleGroup.attach(mesh);
    }
    scene.remove(pivot);
    states[view] = applyPermutation(states[view], perm);
    paintStickers();
    isTurning = false;
    if (settings.onDone) {
      settings.onDone();
    }
  }
  requestAnimationFrame(step);
}

function showMoveButtons() {
  moveList.innerHTML = "";
  const names = Object.keys(puzzleFile.moves);
  if (names.length === 0) {
    moveList.textContent = "No legal moves yet. Add cuts.";
    return;
  }
  for (const name of names) {
    const info = puzzleFile.geometry.move_axes[name];
    const row = document.createElement("div");
    row.className = "row";
    const forward = document.createElement("button");
    forward.textContent = name;
    forward.addEventListener("click", () => turnWithAnimation(name, false));
    const backward = document.createElement("button");
    backward.textContent = name + "'";
    backward.addEventListener("click", () => turnWithAnimation(name, true));
    const label = document.createElement("span");
    label.className = "message";
    label.textContent = " " + info.order + "-fold, " + puzzleFile.moves[name].notes;
    row.appendChild(forward);
    row.appendChild(backward);
    row.appendChild(label);
    moveList.appendChild(row);
  }
}

function showRejected() {
  rejectedList.innerHTML = "";
  if (puzzleFile.rejected_moves.length === 0) {
    rejectedList.textContent = "None.";
    return;
  }
  for (const item of puzzleFile.rejected_moves) {
    const row = document.createElement("div");
    row.textContent = item.name + " (" + item.piece_count + " pieces): " + item.reason;
    rejectedList.appendChild(row);
  }
}

function findExtent(face) {
  let lowest = Infinity;
  for (const vertex of currentPuzzle.shapeVertices) {
    const value = dot(face.normal, vertex);
    if (value < lowest) {
      lowest = value;
    }
  }
  return { lowest: lowest, highest: face.offset };
}

function showFaceChoices() {
  const oldIndex = faceSelect.selectedIndex;
  faceSelect.innerHTML = "";
  const faces = currentPuzzle.shapeFaces;
  for (let i = 0; i < faces.length; i++) {
    const option = document.createElement("option");
    const n = faces[i].normal;
    option.textContent =
      "Face " + (i + 1) + " (" + n.map((value) => value.toFixed(2)).join(", ") + ")";
    option.style.color = colorForFace(i);
    option.style.backgroundColor = "#333";
    faceSelect.appendChild(option);
  }
  if (oldIndex >= 0 && oldIndex < faces.length) {
    faceSelect.selectedIndex = oldIndex;
  }
}

function writeEditor() {
  const text = JSON.stringify({ shape: shapePlanes, cuts: cutPlanes }, (key, value) => {
    if (typeof value === "number") {
      return Math.round(value * 100000) / 100000;
    }
    return value;
  });
  editor.value = text;
}

function buildNow() {
  const shouldFit = fitAfterBuild;
  fitAfterBuild = false;
  statusBox.className = "message";
  try {
    const puzzle = buildPuzzle(puzzleName, shapePlanes, cutPlanes);
    currentPuzzle = puzzle;
    puzzleFile = makePuzzleFile(puzzle, labelSelect.value);
    states.initial = puzzleFile.initial_state.slice();
    states.goal = puzzleFile.solved.slice();
    selectedToken = 0;
    clearSolveResult();
    drawPuzzle();
    showMoveButtons();
    showRejected();
    showFaceChoices();
    writeEditor();
    if (shouldFit) {
      fitCamera();
    }
    statusBox.textContent =
      puzzleFile.slots +
      " stickers, " +
      puzzleFile.pieces.length +
      " pieces, " +
      Object.keys(puzzleFile.moves).length +
      " moves";
  } catch (error) {
    statusBox.className = "message error";
    statusBox.textContent = error.message;
  }
}

function scheduleBuild(shouldFit) {
  if (shouldFit) {
    fitAfterBuild = true;
  }
  clearTimeout(buildTimer);
  buildTimer = setTimeout(buildNow, 150);
}

function makeNumberInput(value, step, onChange) {
  const input = document.createElement("input");
  input.type = "number";
  input.step = step;
  input.value = Math.round(value * 100000) / 100000;
  input.addEventListener("input", () => {
    onChange(readNumber(input, 0));
  });
  return input;
}

function showPlaneRows(container, planes, shouldFitOnChange) {
  container.innerHTML = "";
  for (let index = 0; index < planes.length; index++) {
    const plane = planes[index];
    const row = document.createElement("div");
    row.className = "planeRow";
    const number = document.createElement("span");
    number.textContent = index + 1 + " ";
    row.appendChild(number);
    for (let axis = 0; axis < 3; axis++) {
      row.appendChild(
        makeNumberInput(plane.normal[axis], "0.1", (value) => {
          plane.normal[axis] = value;
          scheduleBuild(shouldFitOnChange);
        })
      );
    }
    const distanceLabel = document.createElement("span");
    distanceLabel.textContent = " dist ";
    row.appendChild(distanceLabel);
    row.appendChild(
      makeNumberInput(plane.offset, "0.05", (value) => {
        plane.offset = value;
        scheduleBuild(shouldFitOnChange);
      })
    );
    const remove = document.createElement("button");
    remove.textContent = "x";
    remove.addEventListener("click", () => {
      planes.splice(index, 1);
      showAllRows();
      scheduleBuild(shouldFitOnChange);
    });
    row.appendChild(remove);
    container.appendChild(row);
  }
}

function showAllRows() {
  showPlaneRows(shapeRows, shapePlanes, true);
  showPlaneRows(cutRows, cutPlanes, false);
}

function setPuzzle(name, shape, cuts) {
  puzzleName = name;
  shapePlanes = copyPlanes(shape);
  cutPlanes = copyPlanes(cuts);
  showAllRows();
  fitAfterBuild = true;
  buildNow();
}

function makeBoxPlanes(halfX, halfY, halfZ) {
  return [
    { normal: [1, 0, 0], offset: halfX },
    { normal: [-1, 0, 0], offset: halfX },
    { normal: [0, 1, 0], offset: halfY },
    { normal: [0, -1, 0], offset: halfY },
    { normal: [0, 0, 1], offset: halfZ },
    { normal: [0, 0, -1], offset: halfZ },
  ];
}

function makePrismPlanes(sides, halfHeight) {
  const planes = [
    { normal: [0, 1, 0], offset: halfHeight },
    { normal: [0, -1, 0], offset: halfHeight },
  ];
  for (let i = 0; i < sides; i++) {
    const angle = (2 * Math.PI * i) / sides;
    planes.push({ normal: [Math.cos(angle), 0, Math.sin(angle)], offset: 1 });
  }
  return planes;
}

function makePyramidPlanes(sides, height) {
  const planes = [{ normal: [0, -1, 0], offset: 1 }];
  const slope = 1 / (1 + height);
  for (let i = 0; i < sides; i++) {
    const angle = (2 * Math.PI * i) / sides;
    planes.push({
      normal: [Math.cos(angle), slope, Math.sin(angle)],
      offset: height / (1 + height),
    });
  }
  return planes;
}

function readSides(input) {
  const sides = Math.round(readNumber(input, 3));
  if (sides < 3) {
    return 3;
  }
  if (sides > 30) {
    return 30;
  }
  return sides;
}

function hasSamePlane(newPlane) {
  const wanted = cleanPlane(newPlane);
  for (const plane of cutPlanes) {
    const other = cleanPlane(plane);
    const flipped = scale(other.normal, -1);
    if (samePoint(wanted.normal, other.normal) && Math.abs(wanted.offset - other.offset) < 0.0001) {
      return true;
    }
    if (samePoint(wanted.normal, flipped) && Math.abs(wanted.offset + other.offset) < 0.0001) {
      return true;
    }
  }
  return false;
}

function addCutIfNew(normal, offset) {
  const plane = { normal: normal.slice(), offset: offset };
  if (!hasSamePlane(plane)) {
    cutPlanes.push(plane);
  }
}

function findChosenFaces() {
  const faces = currentPuzzle.shapeFaces;
  const picked = faces[faceSelect.selectedIndex];
  if (!picked) {
    return [];
  }
  if (!sameKindBox.checked) {
    return [picked];
  }
  const pickedExtent = findExtent(picked);
  const pickedSize = pickedExtent.highest - pickedExtent.lowest;
  const result = [];
  for (const face of faces) {
    const extent = findExtent(face);
    const size = extent.highest - extent.lowest;
    const sameOffset = Math.abs(face.offset - picked.offset) < 0.001;
    const sameArea = Math.abs(face.area - picked.area) < 0.001;
    const sameSize = Math.abs(size - pickedSize) < 0.001;
    if (sameOffset && sameArea && sameSize) {
      result.push(face);
    }
  }
  return result;
}

function addCutAtPosition() {
  const position = readNumber(depthSlider, 0);
  for (const face of findChosenFaces()) {
    const extent = findExtent(face);
    const middle = (extent.lowest + extent.highest) / 2;
    const half = (extent.highest - extent.lowest) / 2;
    addCutIfNew(face.normal, middle + position * half);
  }
  showAllRows();
  scheduleBuild(false);
}

function addEvenCuts() {
  const layers = Math.round(readNumber(layerCount, 2));
  if (layers < 2) {
    return;
  }
  for (const face of findChosenFaces()) {
    const extent = findExtent(face);
    for (let i = 1; i < layers; i++) {
      const offset = extent.lowest + ((extent.highest - extent.lowest) * i) / layers;
      addCutIfNew(face.normal, offset);
    }
  }
  showAllRows();
  scheduleBuild(false);
}

function scramble() {
  clearSolveResult();
  const names = Object.keys(puzzleFile.moves);
  if (names.length === 0) {
    return;
  }
  for (let i = 0; i < 25; i++) {
    const name = names[Math.floor(Math.random() * names.length)];
    turnNow(name, Math.random() < 0.5);
  }
  paintStickers();
}

function downloadFile() {
  const fileToSave = Object.assign({}, puzzleFile, {
    initial_state: states.initial.slice(),
    goal_state: states.goal.slice(),
  });
  const text = JSON.stringify(fileToSave);
  const blob = new Blob([text], { type: "application/json" });
  const link = document.createElement("a");
  link.href = URL.createObjectURL(blob);
  link.download = puzzleFile.name.replace(/[^A-Za-z0-9]+/g, "_") + ".json";
  link.click();
}

function loadJson() {
  try {
    const data = JSON.parse(editor.value);
    setPuzzle("custom puzzle", data.shape, data.cuts);
  } catch (error) {
    statusBox.className = "message error";
    statusBox.textContent = error.message;
  }
}

let solution = null;
let playIndex = 0;
let playing = false;
let flashTimer = null;

function currentDuration() {
  const speed = readNumber(speedSlider, 55) / 100;
  return Math.round(1200 * (1 - speed) * (1 - speed));
}

function parseMoveToken(token) {
  const match = /^([A-Za-z_]+)('?)(\d*)$/.exec(token);
  if (match === null || puzzleFile.moves[match[1]] === undefined) {
    return null;
  }
  return {
    name: match[1],
    backwards: match[2] === "'",
    units: match[3] === "" ? 1 : parseInt(match[3], 10),
  };
}

function applyStepToState(state, step, reverse) {
  let perm = puzzleFile.moves[step.name].perm;
  if (step.backwards !== reverse) {
    perm = invertPermutation(perm);
  }
  let result = state;
  for (let i = 0; i < step.units; i++) {
    result = applyPermutation(result, perm);
  }
  return result;
}

function stateAfterSteps(count) {
  let result = solution.startState.slice();
  for (let i = 0; i < count; i++) {
    result = applyStepToState(result, solution.steps[i], false);
  }
  return result;
}

function stopFlash() {
  if (flashTimer !== null) {
    clearInterval(flashTimer);
    flashTimer = null;
  }
}

function flashSlots(slots) {
  stopFlash();
  let ticks = 0;
  flashTimer = setInterval(() => {
    ticks++;
    const lit = ticks % 2 === 1;
    for (const slot of slots) {
      if (stickerMeshes[slot]) {
        stickerMeshes[slot].material.color.set(lit ? "#ff00ff" : colorOfToken(states[view][slot]));
      }
    }
    if (ticks >= 14) {
      stopFlash();
      paintStickers();
    }
  }, 280);
}

function stopPlaying() {
  playing = false;
  playButton.textContent = "Play";
}

let activeSolve = null;

function clearSolveResult() {
  activeSolve?.abort();
  activeSolve = null;
  stopPlaying();
  stopFlash();
  solution = null;
  player.style.display = "none";
  solveStatus.textContent = "";
  solveStatus.className = "message";
  engineResponse.value = "";
}

function showPlayerPosition() {
  scrubber.value = playIndex;
  let label = "move " + playIndex + " of " + solution.steps.length;
  if (playIndex > 0) {
    label += "   (just did " + solution.tokens[playIndex - 1] + ")";
  }
  progressLabel.textContent = label;
  const chips = moveChips.children;
  for (let i = 0; i < chips.length; i++) {
    let className = "stepChip";
    if (i === playIndex - 1) {
      className += " current";
    } else if (i < playIndex - 1) {
      className += " done";
    }
    chips[i].className = className;
  }
}

function jumpTo(index) {
  if (solution === null || isTurning) {
    return;
  }
  stopPlaying();
  playIndex = index;
  view = "initial";
  document.querySelector("input[value=initial]").checked = true;
  states.initial = stateAfterSteps(index);
  paintStickers();
  showPlayerPosition();
}

function stepForward(afterStep) {
  if (solution === null || isTurning || playIndex >= solution.steps.length) {
    return;
  }
  view = "initial";
  document.querySelector("input[value=initial]").checked = true;
  const step = solution.steps[playIndex];
  turnWithAnimation(step.name, step.backwards, {
    units: step.units,
    duration: currentDuration(),
    fromPlayback: true,
    onDone: () => {
      playIndex++;
      showPlayerPosition();
      if (afterStep) {
        afterStep();
      }
    },
  });
}

function stepBack() {
  if (solution === null || isTurning || playIndex <= 0) {
    return;
  }
  view = "initial";
  document.querySelector("input[value=initial]").checked = true;
  const step = solution.steps[playIndex - 1];
  turnWithAnimation(step.name, !step.backwards, {
    units: step.units,
    duration: currentDuration(),
    fromPlayback: true,
    onDone: () => {
      playIndex--;
      showPlayerPosition();
    },
  });
}

function playLoop() {
  if (!playing || solution === null) {
    return;
  }
  if (playIndex >= solution.steps.length) {
    stopPlaying();
    return;
  }
  stepForward(playLoop);
}

function togglePlay() {
  if (solution === null) {
    return;
  }
  if (playing) {
    stopPlaying();
    return;
  }
  if (playIndex >= solution.steps.length) {
    jumpTo(0);
  }
  playing = true;
  playButton.textContent = "Pause";
  playLoop();
}

function showSolution(response) {
  const tokens = response.moves;
  const steps = [];
  for (const token of tokens) {
    const step = parseMoveToken(token);
    if (step === null) {
      solveStatus.className = "message error";
      solveStatus.textContent = "The engine returned a move this puzzle does not have: " + token;
      return;
    }
    steps.push(step);
  }
  if (tokens.length === 0) {
    solveStatus.textContent = "Already solved: the initial state equals the goal.";
    return;
  }
  solution = { tokens: tokens, steps: steps, startState: states.initial.slice() };
  playIndex = 0;
  scrubber.max = tokens.length;
  moveChips.innerHTML = "";
  if (tokens.length <= 300) {
    for (let i = 0; i < tokens.length; i++) {
      const chip = document.createElement("span");
      chip.className = "stepChip";
      chip.textContent = tokens[i];
      chip.addEventListener("click", () => jumpTo(i + 1));
      moveChips.appendChild(chip);
    }
  } else {
    moveChips.textContent = "Too many moves to list as buttons. Use the slider.";
  }
  let note = "Solved in " + tokens.length + " moves";
  if (response.method === "shortest") {
    note += " (verified, the shortest possible)";
  } else if (response.method === "improved" || response.method === "short_words") {
    note += " (verified, shortened but not proven shortest)";
  } else {
    note += " (verified, not the shortest possible)";
  }
  solveStatus.textContent = note + ". Press Play.";
  player.style.display = "block";
  showPlayerPosition();
}

function describeInputError(error) {
  const state = error.state === "goal" ? "goal state" : "initial state";
  if (error.code === "S1") {
    return "The " + state + " has " + error.found + " numbers but the puzzle has " + error.expected + " slots.";
  }
  if (error.code === "S2") {
    return "The " + state + " has an unknown token " + error.token + " in slot " + error.slot + ".";
  }
  return "The " + state + " uses token " + error.token + " " + error.found + " times but needs " + error.expected + ".";
}

function makeEnginePuzzle() {
  const moves = {};
  for (const name of Object.keys(puzzleFile.moves)) {
    moves[name] = { perm: puzzleFile.moves[name].perm };
  }
  return {
    format_version: 1,
    name: puzzleFile.name,
    slots: puzzleFile.slots,
    tokens: puzzleFile.tokens.map((token) => ({ id: token.id })),
    solved: puzzleFile.solved,
    moves: moves,
    pieces: puzzleFile.pieces,
  };
}

function showEngineAnswer(response) {
  engineResponse.value = JSON.stringify(response, null, 1);
  solveStatus.className = "message";
  if (response.status === "solved") {
    showSolution(response);
  } else if (response.status === "impossible") {
    solveStatus.className = "message error";
    solveStatus.textContent = "Impossible: " + response.message + ". The flashing stickers show where the engine noticed it.";
    flashSlots(response.blame_slots || []);
  } else if (response.status === "invalid_input") {
    solveStatus.className = "message error";
    solveStatus.textContent = response.errors.map(describeInputError).join(" ");
  } else if (response.status === "unknown" && response.reason === "solution_too_long") {
    solveStatus.className = "message error";
    solveStatus.textContent =
      "This state is reachable, but the engine's solution would be about " +
      Math.round(response.estimated_length).toLocaleString() +
      " moves long, too long to list.";
  } else if (response.status === "unknown") {
    solveStatus.className = "message error";
    solveStatus.textContent = "The engine could not decide (" + response.reason + ").";
  } else {
    solveStatus.className = "message error";
    solveStatus.textContent = "The engine reported: " + response.status + " " + JSON.stringify(response.errors || "");
  }
}

function solveInBrowser(body, signal) {
  return new Promise((resolve, reject) => {
    const worker = new Worker(import.meta.env.BASE_URL + "solver-worker.js", { type: "module" });
    const timeout = setTimeout(() => finish({ status: "unknown", reason: "time_limit" }), 60000);
    function finish(answer) {
      clearTimeout(timeout);
      worker.terminate();
      signal.removeEventListener("abort", cancel);
      if (answer) resolve(answer);
      else reject(new Error("Worker stopped"));
    }
    const cancel = () => finish();
    signal.addEventListener("abort", cancel);
    worker.onmessage = event => finish(event.data);
    worker.onerror = cancel;
    worker.postMessage(body);
  });
}

async function solveNow() {
  if (isTurning) return;
  clearSolveResult();
  activeSolve = new AbortController();
  const { signal } = activeSolve;
  solveStatus.textContent = "Solving...";
  const body = { puzzle: makeEnginePuzzle(), current: states.initial, goal: states.goal };
  try {
    const response = import.meta.env.PROD
      ? await solveInBrowser(body, signal)
      : await fetch("/api/solve", {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify(body),
          signal,
        }).then(reply => reply.json());
    if (signal.aborted) return;
    if (response.reason === "engine_not_built") {
      solveStatus.className = "message error";
      solveStatus.textContent = "The engine is not built yet. Run: cmake -S engine -B engine/build && cmake --build engine/build";
      return;
    }
    showEngineAnswer(response);
  } catch (error) {
    if (signal.aborted) return;
    solveStatus.className = "message error";
    solveStatus.textContent = import.meta.env.PROD
      ? "Could not start the browser solver. Reload the page and try again."
      : "Could not reach the engine. Is the dev server (npm run dev) running?";
  }
}

async function checkEngine() {
  if (import.meta.env.PROD) {
    engineNote.textContent = "Runs in your browser";
    return;
  }
  try {
    const reply = await fetch("/api/engine-status");
    const status = await reply.json();
    if (!status.available) {
      engineNote.textContent = "engine not built";
      solveButton.disabled = true;
    }
  } catch (error) {
    engineNote.textContent = "engine not reachable";
    solveButton.disabled = true;
  }
}

solveButton.addEventListener("click", solveNow);
playButton.addEventListener("click", togglePlay);
forwardButton.addEventListener("click", () => {
  stopPlaying();
  stepForward(null);
});
backButton.addEventListener("click", () => {
  stopPlaying();
  stepBack();
});
restartButton.addEventListener("click", () => jumpTo(0));
endButton.addEventListener("click", () => {
  if (solution !== null) {
    jumpTo(solution.steps.length);
  }
});
scrubber.addEventListener("input", () => jumpTo(parseInt(scrubber.value, 10)));
copyMovesButton.addEventListener("click", () => {
  if (solution !== null) {
    navigator.clipboard.writeText(solution.tokens.join(" "));
    copyMovesButton.textContent = "Copied";
    setTimeout(() => {
      copyMovesButton.textContent = "Copy moves";
    }, 1200);
  }
});
checkEngine();

const raycaster = new THREE.Raycaster();
let pointerDownX = 0;
let pointerDownY = 0;

function paintAtPointer(event) {
  const rect = renderer.domElement.getBoundingClientRect();
  const pointer = new THREE.Vector2(
    ((event.clientX - rect.left) / rect.width) * 2 - 1,
    -((event.clientY - rect.top) / rect.height) * 2 + 1
  );
  raycaster.setFromCamera(pointer, camera);
  const hits = raycaster.intersectObjects(stickerMeshes.concat(bodyMeshes), true);
  if (hits.length === 0) {
    return;
  }
  const slot = stickerMeshes.indexOf(hits[0].object);
  if (slot === -1) {
    return;
  }
  clearSolveResult();
  states[view][slot] = selectedToken;
  paintStickers();
}

renderer.domElement.addEventListener("pointerdown", (event) => {
  pointerDownX = event.clientX;
  pointerDownY = event.clientY;
});

renderer.domElement.addEventListener("pointerup", (event) => {
  const dragged = Math.abs(event.clientX - pointerDownX) + Math.abs(event.clientY - pointerDownY);
  if (dragged > 4 || isTurning || puzzleFile === null) {
    return;
  }
  paintAtPointer(event);
});

for (const radio of document.querySelectorAll("input[name=paintTarget]")) {
  radio.addEventListener("change", () => {
    if (radio.checked) {
      view = radio.value;
      paintStickers();
    }
  });
}

for (const preset of presets) {
  const option = document.createElement("option");
  option.textContent = preset.name;
  presetSelect.appendChild(option);
}

presetSelect.addEventListener("change", () => {
  const preset = presets[presetSelect.selectedIndex];
  setPuzzle(preset.name, preset.shape, preset.cuts);
});

document.getElementById("boxButton").addEventListener("click", () => {
  const x = Math.max(0.1, readNumber(document.getElementById("boxX"), 1));
  const y = Math.max(0.1, readNumber(document.getElementById("boxY"), 1));
  const z = Math.max(0.1, readNumber(document.getElementById("boxZ"), 1));
  setPuzzle("box", makeBoxPlanes(x, y, z), []);
});

document.getElementById("prismButton").addEventListener("click", () => {
  const sides = readSides(document.getElementById("prismSides"));
  const height = Math.max(0.1, readNumber(document.getElementById("prismHeight"), 1));
  setPuzzle("prism", makePrismPlanes(sides, height), []);
});

document.getElementById("pyramidButton").addEventListener("click", () => {
  const sides = readSides(document.getElementById("pyramidSides"));
  const height = Math.max(0.1, readNumber(document.getElementById("pyramidHeight"), 2));
  setPuzzle("pyramid", makePyramidPlanes(sides, height), []);
});

document.getElementById("addShapePlane").addEventListener("click", () => {
  shapePlanes.push({ normal: [1, 1, 1], offset: 1.5 });
  showAllRows();
  scheduleBuild(true);
});

document.getElementById("addCutPlane").addEventListener("click", () => {
  cutPlanes.push({ normal: [0, 1, 0], offset: 0.25 });
  showAllRows();
  scheduleBuild(false);
});

document.getElementById("clearCuts").addEventListener("click", () => {
  cutPlanes = [];
  showAllRows();
  scheduleBuild(false);
});

document.getElementById("addDepthCut").addEventListener("click", addCutAtPosition);
document.getElementById("addEvenCuts").addEventListener("click", addEvenCuts);
depthSlider.addEventListener("input", () => {
  depthLabel.textContent = depthSlider.value;
});
labelSelect.addEventListener("change", () => scheduleBuild(false));
document.getElementById("scrambleButton").addEventListener("click", scramble);
document.getElementById("resetButton").addEventListener("click", () => {
  clearSolveResult();
  states[view] = puzzleFile.solved.slice();
  paintStickers();
});
document.getElementById("downloadButton").addEventListener("click", downloadFile);
document.getElementById("loadJsonButton").addEventListener("click", loadJson);
window.addEventListener("resize", resizeView);

presetSelect.selectedIndex = 1;
const firstPreset = presets[1];
resizeView();
setPuzzle(firstPreset.name, firstPreset.shape, firstPreset.cuts);
drawLoop();
