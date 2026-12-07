export const EPSILON = 0.00001;

export function add(a, b) {
  return [a[0] + b[0], a[1] + b[1], a[2] + b[2]];
}

export function subtract(a, b) {
  return [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
}

export function scale(a, number) {
  return [a[0] * number, a[1] * number, a[2] * number];
}

export function dot(a, b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

export function cross(a, b) {
  return [
    a[1] * b[2] - a[2] * b[1],
    a[2] * b[0] - a[0] * b[2],
    a[0] * b[1] - a[1] * b[0],
  ];
}

export function length(a) {
  return Math.sqrt(dot(a, a));
}

export function normalize(a) {
  return scale(a, 1 / length(a));
}

export function average(points) {
  let total = [0, 0, 0];
  for (const point of points) {
    total = add(total, point);
  }
  return scale(total, 1 / points.length);
}

export function samePoint(a, b) {
  return length(subtract(a, b)) < EPSILON;
}

export function samePointSet(listA, listB) {
  if (listA.length !== listB.length) {
    return false;
  }
  for (const pointA of listA) {
    let found = false;
    for (const pointB of listB) {
      if (samePoint(pointA, pointB)) {
        found = true;
      }
    }
    if (!found) {
      return false;
    }
  }
  return true;
}

export function removeDuplicatePoints(points) {
  const result = [];
  for (const point of points) {
    let alreadyThere = false;
    for (const other of result) {
      if (samePoint(point, other)) {
        alreadyThere = true;
      }
    }
    if (!alreadyThere) {
      result.push(point);
    }
  }
  return result;
}

export function polygonArea(points) {
  let total = [0, 0, 0];
  for (let i = 1; i < points.length - 1; i++) {
    const edgeA = subtract(points[i], points[0]);
    const edgeB = subtract(points[i + 1], points[0]);
    total = add(total, cross(edgeA, edgeB));
  }
  return length(total) / 2;
}

export function rotateAroundAxis(point, axis, angle) {
  const cosine = Math.cos(angle);
  const sine = Math.sin(angle);
  const part1 = scale(point, cosine);
  const part2 = scale(cross(axis, point), sine);
  const part3 = scale(axis, dot(axis, point) * (1 - cosine));
  return add(add(part1, part2), part3);
}

export function rotateAroundLine(point, axis, center, angle) {
  const moved = rotateAroundAxis(subtract(point, center), axis, angle);
  return add(moved, center);
}
