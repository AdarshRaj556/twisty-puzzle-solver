import { EPSILON, average, removeDuplicatePoints } from "./vector.js";
import { keepSide, measurePiece } from "./clip.js";

export function cutPiece(piece, normal, offset) {
  const range = measurePiece(piece, normal, offset);
  if (range.highest <= EPSILON || range.lowest >= -EPSILON) {
    return [piece];
  }
  const backPart = keepSide(piece, normal, offset, -1);
  const frontPart = keepSide(piece, [-normal[0], -normal[1], -normal[2]], -offset, -1);
  return [backPart, frontPart];
}

export function cutAllPieces(pieces, cut) {
  const result = [];
  for (const piece of pieces) {
    const parts = cutPiece(piece, cut.normal, cut.offset);
    for (const part of parts) {
      result.push(part);
    }
  }
  return result;
}

export function findSectionCenter(shapePiece, normal, offset) {
  const range = measurePiece(shapePiece, normal, offset);
  if (range.highest <= EPSILON || range.lowest >= -EPSILON) {
    return null;
  }
  const part = keepSide(shapePiece, normal, offset, -1);
  for (const face of part.faces) {
    if (face.color === -1) {
      return average(face.points);
    }
  }
  return null;
}

export function describePiece(piece) {
  const allPoints = [];
  for (const face of piece.faces) {
    for (const point of face.points) {
      allPoints.push(point);
    }
  }
  const vertices = removeDuplicatePoints(allPoints);
  return { vertices: vertices, center: average(vertices) };
}

export function collectStickers(pieces) {
  const stickers = [];
  for (let i = 0; i < pieces.length; i++) {
    for (const face of pieces[i].faces) {
      if (face.color >= 0) {
        stickers.push({
          pieceIndex: i,
          points: face.points,
          color: face.color,
          center: average(face.points),
        });
      }
    }
  }
  return stickers;
}
