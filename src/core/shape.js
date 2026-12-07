import { EPSILON, length, normalize, polygonArea } from "./vector.js";
import { keepSide, measurePiece } from "./clip.js";

export function cleanPlane(plane) {
  const size = length(plane.normal);
  if (size < EPSILON) {
    throw new Error("A plane has a normal of length zero");
  }
  return { normal: normalize(plane.normal), offset: plane.offset / size };
}

function makeBox(halfSize) {
  const faces = [];
  const corners = [
    [-1, -1],
    [1, -1],
    [1, 1],
    [-1, 1],
  ];
  for (let axis = 0; axis < 3; axis++) {
    for (const side of [-1, 1]) {
      const first = (axis + 1) % 3;
      const second = (axis + 2) % 3;
      const points = [];
      for (const corner of corners) {
        const point = [0, 0, 0];
        point[axis] = side * halfSize;
        point[first] = corner[0] * halfSize;
        point[second] = corner[1] * halfSize;
        points.push(point);
      }
      faces.push({ points: points, color: -2 });
    }
  }
  return { faces: faces };
}

export function makeShape(planes) {
  let piece = makeBox(50);
  const cleanedPlanes = [];
  for (let i = 0; i < planes.length; i++) {
    const plane = cleanPlane(planes[i]);
    cleanedPlanes.push(plane);
    const range = measurePiece(piece, plane.normal, plane.offset);
    if (range.highest <= EPSILON) {
      continue;
    }
    if (range.lowest >= -EPSILON) {
      throw new Error("Shape plane " + (i + 1) + " removes the whole shape");
    }
    piece = keepSide(piece, plane.normal, plane.offset, i);
  }

  const usedColors = [];
  for (const face of piece.faces) {
    if (face.color === -2) {
      throw new Error("The shape planes do not close the shape. Add more planes.");
    }
    if (!usedColors.includes(face.color)) {
      usedColors.push(face.color);
    }
  }
  usedColors.sort((a, b) => a - b);
  for (const face of piece.faces) {
    face.color = usedColors.indexOf(face.color);
  }
  const faces = [];
  for (let newColor = 0; newColor < usedColors.length; newColor++) {
    const plane = cleanedPlanes[usedColors[newColor]];
    let area = 0;
    for (const face of piece.faces) {
      if (face.color === newColor) {
        area = polygonArea(face.points);
      }
    }
    faces.push({ normal: plane.normal, offset: plane.offset, area: area });
  }
  return { piece: piece, faceCount: usedColors.length, faces: faces };
}
