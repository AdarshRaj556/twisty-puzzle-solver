import {
  EPSILON,
  add,
  subtract,
  scale,
  dot,
  cross,
  normalize,
  average,
  removeDuplicatePoints,
} from "./vector.js";

export function clipPolygon(points, normal, offset) {
  const result = [];
  for (let i = 0; i < points.length; i++) {
    const current = points[i];
    const next = points[(i + 1) % points.length];
    const currentValue = dot(normal, current) - offset;
    const nextValue = dot(normal, next) - offset;
    const currentIsInside = currentValue <= EPSILON;
    const nextIsInside = nextValue <= EPSILON;
    if (currentIsInside) {
      result.push(current);
    }
    if (currentIsInside !== nextIsInside) {
      const fraction = currentValue / (currentValue - nextValue);
      const crossingPoint = add(current, scale(subtract(next, current), fraction));
      result.push(crossingPoint);
    }
  }
  return result;
}

function sortAroundNormal(points, normal) {
  const center = average(points);
  let helper = [1, 0, 0];
  if (Math.abs(normal[0]) > 0.9) {
    helper = [0, 1, 0];
  }
  const sideways = normalize(cross(normal, helper));
  const upwards = cross(normal, sideways);
  const withAngles = [];
  for (const point of points) {
    const fromCenter = subtract(point, center);
    const angle = Math.atan2(dot(fromCenter, upwards), dot(fromCenter, sideways));
    withAngles.push({ point: point, angle: angle });
  }
  withAngles.sort((a, b) => a.angle - b.angle);
  return withAngles.map((item) => item.point);
}

export function measurePiece(piece, normal, offset) {
  let highest = -Infinity;
  let lowest = Infinity;
  for (const face of piece.faces) {
    for (const point of face.points) {
      const value = dot(normal, point) - offset;
      if (value > highest) {
        highest = value;
      }
      if (value < lowest) {
        lowest = value;
      }
    }
  }
  return { highest: highest, lowest: lowest };
}

export function keepSide(piece, normal, offset, capColor) {
  const newFaces = [];
  const planePoints = [];
  for (const face of piece.faces) {
    const clipped = removeDuplicatePoints(clipPolygon(face.points, normal, offset));
    if (clipped.length < 3) {
      continue;
    }
    newFaces.push({ points: clipped, color: face.color });
    for (const point of clipped) {
      if (Math.abs(dot(normal, point) - offset) <= EPSILON) {
        planePoints.push(point);
      }
    }
  }
  const capPoints = removeDuplicatePoints(planePoints);
  if (capPoints.length >= 3) {
    newFaces.push({ points: sortAroundNormal(capPoints, normal), color: capColor });
  }
  return { faces: newFaces };
}
