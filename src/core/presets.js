const GOLDEN = (1 + Math.sqrt(5)) / 2;

export function cubeShape() {
  const planes = [];
  for (let axis = 0; axis < 3; axis++) {
    for (const side of [-1, 1]) {
      const normal = [0, 0, 0];
      normal[axis] = side;
      planes.push({ normal: normal, offset: 1 });
    }
  }
  return planes;
}

export function cubeCuts(layers) {
  const cuts = [];
  for (let i = 1; i < layers; i++) {
    const position = -1 + (2 * i) / layers;
    cuts.push({ normal: [1, 0, 0], offset: position });
    cuts.push({ normal: [0, 1, 0], offset: position });
    cuts.push({ normal: [0, 0, 1], offset: position });
  }
  return cuts;
}

export function skewbCuts() {
  return [
    { normal: [1, 1, 1], offset: 0 },
    { normal: [1, 1, -1], offset: 0 },
    { normal: [1, -1, 1], offset: 0 },
    { normal: [-1, 1, 1], offset: 0 },
  ];
}

export function tetrahedronShape() {
  return [
    { normal: [1, 1, 1], offset: Math.sqrt(3) },
    { normal: [1, -1, -1], offset: Math.sqrt(3) },
    { normal: [-1, 1, -1], offset: Math.sqrt(3) },
    { normal: [-1, -1, 1], offset: Math.sqrt(3) },
  ];
}

export function pyraminxCuts() {
  const cuts = [];
  for (const plane of tetrahedronShape()) {
    cuts.push({ normal: plane.normal, offset: -plane.offset / 3 });
    cuts.push({ normal: plane.normal, offset: (-plane.offset * 5) / 3 });
  }
  return cuts;
}

export function octahedronShape() {
  const planes = [];
  for (const x of [-1, 1]) {
    for (const y of [-1, 1]) {
      for (const z of [-1, 1]) {
        planes.push({ normal: [x, y, z], offset: Math.sqrt(3) });
      }
    }
  }
  return planes;
}

export function dodecahedronNormals() {
  const normals = [];
  for (const a of [-1, 1]) {
    for (const b of [-1, 1]) {
      normals.push([0, a, b * GOLDEN]);
      normals.push([a, b * GOLDEN, 0]);
      normals.push([b * GOLDEN, 0, a]);
    }
  }
  return normals;
}

export function dodecahedronShape() {
  const planes = [];
  for (const normal of dodecahedronNormals()) {
    planes.push({ normal: normal, offset: 1 });
  }
  return planes;
}

export function dodecahedronCuts(depth) {
  const cuts = [];
  for (const normal of dodecahedronNormals()) {
    cuts.push({ normal: normal, offset: depth });
  }
  return cuts;
}
