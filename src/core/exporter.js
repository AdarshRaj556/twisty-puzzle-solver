const FACE_COLORS = [
  "#ffffff",
  "#ffd500",
  "#009b48",
  "#0046ad",
  "#b71234",
  "#ff5800",
  "#8a2be2",
  "#00bcd4",
  "#9acd32",
  "#ff69b4",
  "#a0522d",
  "#808080",
];

export function colorForFace(faceNumber) {
  if (faceNumber < FACE_COLORS.length) {
    return FACE_COLORS[faceNumber];
  }
  return "hsl(" + ((faceNumber * 47) % 360) + ", 70%, 55%)";
}

function roundNumber(number) {
  const rounded = Math.round(number * 1000000) / 1000000;
  if (rounded === 0) {
    return 0;
  }
  return rounded;
}

function roundPoint(point) {
  return [roundNumber(point[0]), roundNumber(point[1]), roundNumber(point[2])];
}

function roundPolygon(points) {
  return points.map(roundPoint);
}

export function makePuzzleFile(puzzle, labelMode) {
  const slotCount = puzzle.stickers.length;

  const tokens = [];
  const solved = [];
  if (labelMode === "numbers") {
    for (let i = 0; i < slotCount; i++) {
      tokens.push({
        id: i,
        label: "number " + (i + 1),
        appearance: { color: colorForFace(puzzle.stickers[i].color), text: String(i + 1) },
      });
      solved.push(i);
    }
  } else {
    for (let face = 0; face < puzzle.faceCount; face++) {
      tokens.push({
        id: face,
        label: "face " + (face + 1),
        appearance: { color: colorForFace(face) },
      });
    }
    for (const sticker of puzzle.stickers) {
      solved.push(sticker.color);
    }
  }

  const pieceNumbers = [];
  const pieceSlots = [];
  for (let slot = 0; slot < slotCount; slot++) {
    const pieceIndex = puzzle.stickers[slot].pieceIndex;
    let position = pieceNumbers.indexOf(pieceIndex);
    if (position === -1) {
      pieceNumbers.push(pieceIndex);
      pieceSlots.push([]);
      position = pieceNumbers.length - 1;
    }
    pieceSlots[position].push(slot);
  }

  const moves = {};
  const moveAxes = {};
  for (const move of puzzle.moves) {
    moves[move.name] = {
      perm: move.perm,
      notes:
        "turn " +
        move.pieceCount +
        " pieces by " +
        roundNumber(move.angleDegrees) +
        " degrees (order " +
        move.order +
        ")",
    };
    moveAxes[move.name] = {
      axis: roundPoint(move.axis),
      center: roundPoint(move.center),
      angle_deg: roundNumber(move.angleDegrees),
      order: move.order,
    };
  }

  const slotPositions = [];
  const stickerPolygons = [];
  for (const sticker of puzzle.stickers) {
    slotPositions.push(roundPoint(sticker.center));
    stickerPolygons.push(roundPolygon(sticker.points));
  }

  const piecePolygons = [];
  for (const pieceIndex of pieceNumbers) {
    const polygons = [];
    for (const face of puzzle.pieces[pieceIndex].faces) {
      polygons.push(roundPolygon(face.points));
    }
    piecePolygons.push(polygons);
  }

  const rejectedMoves = [];
  for (const item of puzzle.rejected) {
    rejectedMoves.push({
      name: item.name,
      piece_count: item.pieceCount,
      reason: item.reason,
    });
  }

  return {
    format_version: 1,
    name: puzzle.name,
    slots: slotCount,
    tokens: tokens,
    solved: solved,
    initial_state: solved.slice(),
    moves: moves,
    geometry: {
      slot_positions: slotPositions,
      move_axes: moveAxes,
      sticker_polygons: stickerPolygons,
      piece_polygons: piecePolygons,
    },
    pieces: pieceSlots,
    rejected_moves: rejectedMoves,
  };
}
