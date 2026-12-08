import { makeShape, cleanPlane } from "./shape.js";
import { cutAllPieces, describePiece, collectStickers } from "./pieces.js";
import { findMoves } from "./moves.js";

export function buildPuzzle(name, shapePlanes, cutPlanes) {
  const shape = makeShape(shapePlanes);
  let pieces = [shape.piece];
  for (const cut of cutPlanes) {
    pieces = cutAllPieces(pieces, cleanPlane(cut));
  }
  const pieceInfos = [];
  for (const piece of pieces) {
    pieceInfos.push(describePiece(piece));
  }
  const stickers = collectStickers(pieces);
  const found = findMoves(pieceInfos, stickers, cutPlanes, shape.piece);
  return {
    name: name,
    faceCount: shape.faceCount,
    shapeFaces: shape.faces,
    shapeVertices: describePiece(shape.piece).vertices,
    pieces: pieces,
    pieceInfos: pieceInfos,
    stickers: stickers,
    moves: found.moves,
    rejected: found.rejected,
  };
}
