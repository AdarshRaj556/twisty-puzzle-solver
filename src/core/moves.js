import { EPSILON, dot, rotateAroundLine, samePoint, samePointSet } from "./vector.js";
import { cleanPlane } from "./shape.js";
import { findSectionCenter } from "./pieces.js";

const MAX_ORDER = 12;
const LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

function letterName(number) {
  let name = "";
  let rest = number;
  while (rest >= 0) {
    name = LETTERS[rest % 26] + name;
    rest = Math.floor(rest / 26) - 1;
  }
  return name;
}

function makeDirectionPositive(plane) {
  for (let i = 0; i < 3; i++) {
    if (Math.abs(plane.normal[i]) > EPSILON) {
      if (plane.normal[i] < 0) {
        return {
          normal: [-plane.normal[0], -plane.normal[1], -plane.normal[2]],
          offset: -plane.offset,
        };
      }
      return plane;
    }
  }
  return plane;
}

function groupCutsIntoAxes(cuts) {
  const axes = [];
  for (const cut of cuts) {
    const plane = makeDirectionPositive(cleanPlane(cut));
    let foundAxis = null;
    for (const axis of axes) {
      if (samePoint(axis.direction, plane.normal)) {
        foundAxis = axis;
      }
    }
    if (foundAxis === null) {
      foundAxis = { direction: plane.normal, offsets: [] };
      axes.push(foundAxis);
    }
    let alreadyThere = false;
    for (const offset of foundAxis.offsets) {
      if (Math.abs(offset - plane.offset) < EPSILON) {
        alreadyThere = true;
      }
    }
    if (!alreadyThere) {
      foundAxis.offsets.push(plane.offset);
    }
  }
  for (const axis of axes) {
    axis.offsets.sort((a, b) => a - b);
  }
  return axes;
}

function makeLayerBounds(offsets) {
  const bounds = [];
  let previous = -Infinity;
  for (const offset of offsets) {
    bounds.push({ low: previous, high: offset });
    previous = offset;
  }
  bounds.push({ low: previous, high: Infinity });
  return bounds;
}

function findLayerMembers(pieceInfos, direction, bound) {
  const members = [];
  for (let i = 0; i < pieceInfos.length; i++) {
    const position = dot(pieceInfos[i].center, direction);
    if (position > bound.low && position < bound.high) {
      members.push(i);
    }
  }
  return members;
}

function isComplementOfKept(members, keptLayers, totalPieces) {
  for (const kept of keptLayers) {
    if (kept.length + members.length !== totalPieces) {
      continue;
    }
    let overlaps = false;
    for (const piece of members) {
      if (kept.includes(piece)) {
        overlaps = true;
      }
    }
    if (!overlaps) {
      return true;
    }
  }
  return false;
}

function tryRotation(direction, center, angle, members, pieceInfos, stickers) {
  const usedTargets = [];
  for (const pieceNumber of members) {
    const movedVertices = [];
    for (const vertex of pieceInfos[pieceNumber].vertices) {
      movedVertices.push(rotateAroundLine(vertex, direction, center, angle));
    }
    let target = -1;
    for (const other of members) {
      if (usedTargets.includes(other)) {
        continue;
      }
      if (samePointSet(movedVertices, pieceInfos[other].vertices)) {
        target = other;
        break;
      }
    }
    if (target === -1) {
      return {
        ok: false,
        reason: "piece " + pieceNumber + " does not land on a piece of the same layer",
      };
    }
    usedTargets.push(target);
  }

  const perm = [];
  for (let i = 0; i < stickers.length; i++) {
    perm.push(i);
  }
  for (let i = 0; i < stickers.length; i++) {
    if (!members.includes(stickers[i].pieceIndex)) {
      continue;
    }
    const movedPoints = [];
    for (const point of stickers[i].points) {
      movedPoints.push(rotateAroundLine(point, direction, center, angle));
    }
    let target = -1;
    for (let j = 0; j < stickers.length; j++) {
      if (samePointSet(movedPoints, stickers[j].points)) {
        target = j;
        break;
      }
    }
    if (target === -1) {
      return { ok: false, reason: "sticker " + i + " lands on no sticker" };
    }
    perm[i] = target;
  }
  return { ok: true, perm: perm };
}

function findCenters(shapePiece, direction, bound) {
  const centers = [];
  for (const offset of [bound.low, bound.high]) {
    if (!isFinite(offset)) {
      continue;
    }
    const center = findSectionCenter(shapePiece, direction, offset);
    if (center === null) {
      continue;
    }
    let alreadyThere = false;
    for (const other of centers) {
      if (samePoint(other, center)) {
        alreadyThere = true;
      }
    }
    if (!alreadyThere) {
      centers.push(center);
    }
  }
  if (centers.length === 0) {
    centers.push([0, 0, 0]);
  }
  return centers;
}

function searchLayer(direction, centers, members, pieceInfos, stickers) {
  let halfTurnReason = "";
  for (const center of centers) {
    for (let order = MAX_ORDER; order >= 2; order--) {
      const angle = (2 * Math.PI) / order;
      const attempt = tryRotation(direction, center, angle, members, pieceInfos, stickers);
      if (attempt.ok) {
        return { ok: true, order: order, perm: attempt.perm, center: center };
      }
      if (order === 2 && halfTurnReason === "") {
        halfTurnReason = attempt.reason;
      }
    }
  }
  return { ok: false, reason: "no turn fits: " + halfTurnReason };
}

export function findMoves(pieceInfos, stickers, cuts, shapePiece) {
  const axes = groupCutsIntoAxes(cuts);
  const moves = [];
  const rejected = [];
  for (let a = 0; a < axes.length; a++) {
    const axis = axes[a];
    const bounds = makeLayerBounds(axis.offsets);
    const keptLayers = [];
    for (let l = 0; l < bounds.length; l++) {
      const members = findLayerMembers(pieceInfos, axis.direction, bounds[l]);
      if (members.length === 0) {
        continue;
      }
      if (members.length * 2 > pieceInfos.length) {
        continue;
      }
      if (isComplementOfKept(members, keptLayers, pieceInfos.length)) {
        continue;
      }
      keptLayers.push(members);
      const name = letterName(a) + letterName(l).toLowerCase();
      const centers = findCenters(shapePiece, axis.direction, bounds[l]);
      const result = searchLayer(axis.direction, centers, members, pieceInfos, stickers);
      if (result.ok) {
        moves.push({
          name: name,
          axis: axis.direction,
          center: result.center,
          layer: l,
          order: result.order,
          angleDegrees: 360 / result.order,
          pieceCount: members.length,
          perm: result.perm,
        });
      } else {
        rejected.push({
          name: name,
          axis: axis.direction,
          layer: l,
          pieceCount: members.length,
          reason: result.reason,
        });
      }
    }
  }
  return { moves: moves, rejected: rejected };
}
