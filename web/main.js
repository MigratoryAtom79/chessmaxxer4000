
import createChessEngine from "./chessmaxxer4000web.js";

const wasm = await createChessEngine();

const START_FEN =
    "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

const boardElement = document.querySelector("#board");
const fenInput = document.querySelector("#fenInput");
const fenError = document.querySelector("#fenError");
const statusText = document.querySelector("#engineStatus");
const statusDot = document.querySelector("#statusDot");

const files = "abcdefgh";

const pieceCodes = {
  P: "wp", N: "wn", B: "wb", R: "wr", Q: "wq", K: "wk",
  p: "bp", n: "bn", b: "bb", r: "br", q: "bq", k: "bk"
};

let engine;
let currentFen = START_FEN;
let legalMoves = [];
let selectedSquare = null;
let flipped = false;
let history = [];
let cursor = 0;
let lastMove = null;
let engineThinking = false;

// Engine search worker

let engineWorker = null;
let engineWorkerFailed = false;
let searchRequestId = 0;
const searchRequests = new Map();

function  startEngineWorker() {
  try {
    engineWorker = new Worker(
        new URL("./engineWorker.js", import.meta.url),
        { type: "module" }
    );

    engineWorker.addEventListener("message", event => {
      const { id, afterFen, error } = event.data ?? {};
      const pending = searchRequests.get(id);

      if (!pending) return;

      searchRequests.delete(id);

      if (error) {
        pending.reject(new Error(error));
      } else {
        pending.resolve({ afterFen });
      }
    });

    engineWorker.addEventListener("error", event => {
      engineWorkerFailed = true;
      console.error("Engine worker error:", event.message);

      for (const pending of searchRequests.values()) {
        pending.reject(
            new Error(event.message || "Engine worker failed.")
        );
      }

      searchRequests.clear();
    });
  } catch (error) {
    engineWorkerFailed = true;
    console.error(error);
  }
}

function runEngineSearchSync(fen) {
  const beforeFen = fen;

  setPosition(beforeFen);
  engine.play_move();

  const afterFen = getFen();

  setPosition(beforeFen);

  if (afterFen === beforeFen) {
    throw new Error("The engine did not change the position.");
  }

  return { afterFen };
}

function requestEngineMove(fen) {
  if (!engineWorker || engineWorkerFailed) {
    return Promise.resolve(runEngineSearchSync(fen));
  }

  return new Promise((resolve, reject) => {
    const id = ++searchRequestId;

    searchRequests.set(id, { resolve, reject });
    engineWorker.postMessage({ id, fen });
  });
}

// Engine API

function callFirst(object, names, ...args) {
  for (const name of names) {
    if (typeof object?.[name] === "function") {
      return object[name](...args);
    }
  }

  throw new Error(`WebEngine is missing: ${names.join(" or ")}`);
}

function getFen() {
  return callFirst(engine, [
    "get_position",
    "getPosition",
    "getFen",
    "get_fen"
  ]);
}

function getLegalMoves() {
  const vector = callFirst(engine, [
    "get_legal_moves",
    "getLegalMoves"
  ]);

  if (Array.isArray(vector)) {
    return vector;
  }

  const result = [];

  try {
    for (let i = 0; i < vector.size(); i++) {
      result.push(vector.get(i));
    }
  } finally {
    vector.delete?.();
  }

  return result;
}

function setPosition(fen) {
  const accepted = callFirst(engine, [
    "set_position",
    "setPosition"
  ], fen);

  if (accepted === false) {
    throw new Error("The engine rejected this FEN position.");
  }

  currentFen = getFen();
}

// FEN utilities

function parseFen(fen) {
  const fields = fen.trim().split(/\s+/);

  if (fields.length < 4) {
    throw new Error("FEN must contain at least four fields.");
  }

  const ranks = fields[0].split("/");

  if (ranks.length !== 8) {
    throw new Error("FEN must contain eight ranks.");
  }

  const squares = Array(64).fill(null);

  ranks.forEach((rankText, row) => {
    let file = 0;

    for (const char of rankText) {
      if (/^[1-8]$/.test(char)) {
        file += Number(char);
      } else if (pieceCodes[char]) {
        if (file >= 8) {
          throw new Error("Invalid FEN rank.");
        }

        const rank = 7 - row;
        squares[rank * 8 + file] = char;
        file++;
      } else {
        throw new Error(`Invalid FEN piece: ${char}`);
      }
    }

    if (file !== 8) {
      throw new Error(
          "Each FEN rank must describe exactly eight squares."
      );
    }
  });

  return { fields, squares };
}

function squareName(index) {
  return files[index % 8] + (Math.floor(index / 8) + 1);
}

function squareIndex(name) {
  return (Number(name[1]) - 1) * 8 + files.indexOf(name[0]);
}

function pieceAt(index) {
  return parseFen(currentFen).squares[index];
}

function isPieceOfSide(piece, side) {
  if (!piece) return false;

  return side === "w"
      ? piece === piece.toUpperCase()
      : piece === piece.toLowerCase();
}

// Detect the engine's move by comparing the board before and after play_move().
function detectMove(beforeFen, afterFen) {
  const before = parseFen(beforeFen).squares;
  const after = parseFen(afterFen).squares;
  const side = parseFen(beforeFen).fields[1];

  const fromCandidates = [];
  const toCandidates = [];

  for (let i = 0; i < 64; i++) {
    if (before[i] !== after[i]) {
      if (isPieceOfSide(before[i], side)) {
        fromCandidates.push(i);
      }

      if (isPieceOfSide(after[i], side)) {
        toCandidates.push(i);
      }
    }
  }

  if (!fromCandidates.length || !toCandidates.length) {
    return null;
  }

  // Prioritize the king to identify castling correctly.
  const king = side === "w" ? "K" : "k";

  let from = fromCandidates.find(i => before[i] === king);
  let to;

  if (from !== undefined) {
    to = toCandidates.find(i => after[i] === king);
  } else {
    from = fromCandidates.find(i => after[i] === null);
    to = toCandidates.find(i => before[i] !== after[i]);
  }

  if (from === undefined || to === undefined) {
    return null;
  }

  let move = squareName(from) + squareName(to);

  const promotedPiece = after[to];

  if (
      before[from]?.toLowerCase() === "p" &&
      promotedPiece?.toLowerCase() !== "p"
  ) {
    move += promotedPiece.toLowerCase();
  }

  return move;
}

// UI utilities

function setStatus(message, state = "") {
  statusText.textContent = message;
  statusDot.className = `status-dot ${state}`;
}

function showFenError(message = "") {
  fenError.textContent = message;
}

function isGameOver() {
  return engine.is_checkmate() ||
      engine.is_draw() ||
      engine.is_stalemate();
}

// Board rendering

function renderBoard(
    isCheck = false,
    isCheckmate = false,
    isDraw = false
) {
  const { squares } = parseFen(currentFen);
  const sideToMove = currentFen.split(" ")[1];

  const kingPiece = sideToMove === "w" ? "K" : "k";
  const opponentKingPiece = sideToMove === "w" ? "k" : "K";

  const kingIndex = squares.findIndex(piece => piece === kingPiece);
  const opponentKingIndex = squares.findIndex(
      piece => piece === opponentKingPiece
  );

  const legalTargets = selectedSquare === null
      ? []
      : legalMoves
          .filter(move => move.slice(0, 2) === squareName(selectedSquare))
          .map(move => squareIndex(move.slice(2, 4)));

  boardElement.replaceChildren();

  for (let visualRank = 0; visualRank < 8; visualRank++) {
    for (let visualFile = 0; visualFile < 8; visualFile++) {
      const file = flipped ? 7 - visualFile : visualFile;
      const rank = flipped ? visualRank : 7 - visualRank;
      const index = rank * 8 + file;
      const piece = squares[index];

      const square = document.createElement("button");

      square.type = "button";
      square.className =
          `square ${(rank + file) % 2 === 1 ? "light" : "dark"}`;

      square.dataset.square = squareName(index);
      square.setAttribute("role", "gridcell");

      square.setAttribute(
          "aria-label",
          `${squareName(index)}${piece ? ` ${piece}` : ""}`
      );

      if (selectedSquare === index) {
        square.classList.add("selected");
      }

      if (lastMove?.includes(index)) {
        square.classList.add("last-move");
      }

      if (legalTargets.includes(index)) {
        square.classList.add(
            piece ? "legal-capture" : "legal-target"
        );
      }

      if (isCheck && index === kingIndex) {
        square.classList.add("in-check");
      }

      if (piece) {
        const image = document.createElement("img");

        image.src = `./assets/${pieceCodes[piece]}.svg`;
        image.alt = piece;
        image.draggable = false;

        if ((isCheckmate || isDraw) && index === kingIndex) {
          image.classList.add("checkmated");

          image.animate(
              [
                { transform: "rotate(0deg)" },
                { transform: "rotate(90deg)" }
              ],
              {
                duration: 250,
                easing: "ease-out",
                fill: "forwards"
              }
          );
        }

        if (isDraw && index === opponentKingIndex) {
          image.classList.add("checkmated");

          image.animate(
              [
                { transform: "rotate(0deg)" },
                { transform: "rotate(90deg)" }
              ],
              {
                duration: 250,
                easing: "ease-out",
                fill: "forwards"
              }
          );
        }

        square.append(image);
      }

      square.addEventListener("click", () => onSquareClick(index));
      boardElement.append(square);
    }
  }
}

function onSquareClick(index) {
  if (engineThinking || isGameOver()) return;

  const name = squareName(index);

  if (selectedSquare !== null) {
    const from = squareName(selectedSquare);

    const candidates = legalMoves.filter(
        move => move.slice(0, 2) === from &&
            move.slice(2, 4) === name
    );

    if (candidates.length) {
      let move = candidates[0];

      const promotionMoves = candidates.filter(
          candidate => candidate.length === 5
      );

      if (promotionMoves.length > 0) {
        const promotion = (
            prompt("Promote to: q, r, b, or n", "q") || "q"
        ).toLowerCase()[0];

        move = promotionMoves.find(
            candidate => candidate[4] === promotion
        );

        if (!move) {
          showFenError("Invalid promotion choice.");
          return;
        }
      }

      playMove(move);
      return;
    }
  }

  const piece = pieceAt(index);
  const sideToMove = parseFen(currentFen).fields[1];

  if (piece && isPieceOfSide(piece, sideToMove)) {
    selectedSquare = index;
  } else {
    selectedSquare = null;
  }

  renderBoard(
      engine.is_check(),
      engine.is_checkmate(),
      engine.is_draw()
  );
}

// Move animations

function getPieceRect(square) {
  const element = boardElement.querySelector(
      `[data-square="${square}"] img`
  );

  return element?.getBoundingClientRect() ?? null;
}

function animatePiece(from, to, startRect) {
  if (!startRect) return;

  const destination = boardElement.querySelector(
      `[data-square="${to}"] img`
  );

  if (!destination) return;

  const endRect = destination.getBoundingClientRect();

  const dx = startRect.left - endRect.left;
  const dy = startRect.top - endRect.top;

  destination.animate(
      [
        { transform: `translate(${dx}px, ${dy}px)` },
        { transform: "translate(0, 0)" }
      ],
      {
        duration: 180,
        easing: "cubic-bezier(0.2, 0.8, 0.2, 1)"
      }
  );
}

function animateMove(uci, beforeFen) {
  const from = uci.slice(0, 2);
  const to = uci.slice(2, 4);

  const movingPieceRect = getPieceRect(from);

  const fromIndex = squareIndex(from);
  const toIndex = squareIndex(to);

  const isCastling = Math.abs(toIndex - fromIndex) === 2;

  let rookFrom = null;
  let rookTo = null;
  let rookRect = null;

  if (isCastling) {
    const rank = from[1];

    if (to[0] === "g") {
      rookFrom = `h${rank}`;
      rookTo = `f${rank}`;
    } else {
      rookFrom = `a${rank}`;
      rookTo = `d${rank}`;
    }

    rookRect = getPieceRect(rookFrom);
  }

  // The board has already been rendered in its new state.
  requestAnimationFrame(() => {
    animatePiece(from, to, movingPieceRect);

    if (isCastling) {
      animatePiece(rookFrom, rookTo, rookRect);
    }
  });
}

// Move execution and history

function recordMove(uci, fen) {
  if (cursor < history.length - 1) {
    history = history.slice(0, cursor + 1);
  }

  currentFen = fen;

  history.push({
    fen: currentFen,
    move: uci
  });

  cursor = history.length - 1;

  lastMove = [
    squareIndex(uci.slice(0, 2)),
    squareIndex(uci.slice(2, 4))
  ];

  selectedSquare = null;
  showFenError("");

  refresh();
}

function playMove(uci) {
  if (engineThinking || isGameOver()) return;

  try {
    const from = uci.slice(0, 2);
    const to = uci.slice(2, 4);
    const promotion = uci.length === 5 ? uci[4] : "";

    const fromIndex = squareIndex(from);
    const toIndex = squareIndex(to);

    const movingPieceRect = getPieceRect(from);
    const isCastling = Math.abs(toIndex - fromIndex) === 2;

    let rookFrom = null;
    let rookTo = null;
    let rookRect = null;

    if (isCastling) {
      const rank = from[1];

      if (to[0] === "g") {
        rookFrom = `h${rank}`;
        rookTo = `f${rank}`;
      } else {
        rookFrom = `a${rank}`;
        rookTo = `d${rank}`;
      }

      rookRect = getPieceRect(rookFrom);
    }

    const success = engine.make_move(from, to, promotion);

    if (!success) {
      showFenError(`Illegal move: ${uci}`);
      return;
    }

    const newFen = getFen();

    recordMove(uci, newFen);

    requestAnimationFrame(() => {
      animatePiece(from, to, movingPieceRect);

      if (isCastling) {
        animatePiece(rookFrom, rookTo, rookRect);
      }
    });

    // The engine plays Black after the human plays White.
    if (parseFen(currentFen).fields[1] === "b" && !isGameOver()) {
      requestAnimationFrame(engineTurn);
    }
  } catch (error) {
    showFenError(error.message);
    console.error(error);
  }
}

// Engine turn

async function engineTurn() {
  if (engineThinking || isGameOver()) return;

  // Only let the engine play when Black is to move.
  if (parseFen(currentFen).fields[1] !== "b") return;

  engineThinking = true;
  setStatus("Engine thinking...", "ready");

  try {
    // Let the human move animation finish before the engine replies.
    await new Promise(resolve => setTimeout(resolve, 220));

    if (isGameOver()) return;

    const beforeFen = currentFen;

    // The C++ search runs inside a worker so the board never freezes.
    const { afterFen } = await requestEngineMove(beforeFen);

    if (afterFen === beforeFen) {
      throw new Error("The engine did not change the position.");
    }

    const move = detectMove(beforeFen, afterFen);

    if (!move) {
      setPosition(afterFen);
      refresh();

      throw new Error("Could not determine the engine's move.");
    }

    const from = move.slice(0, 2);
    const to = move.slice(2, 4);
    const promotion = move.length === 5 ? move[4] : "";

    // Capture the layout before the board is re-rendered so the piece
    // animates from its old square to its new one.
    const movingPieceRect = getPieceRect(from);

    const fromIndex = squareIndex(from);
    const toIndex = squareIndex(to);
    const isCastling = Math.abs(toIndex - fromIndex) === 2;

    let rookFrom = null;
    let rookTo = null;
    let rookRect = null;

    if (isCastling) {
      const rank = from[1];

      if (to[0] === "g") {
        rookFrom = `h${rank}`;
        rookTo = `f${rank}`;
      } else {
        rookFrom = `a${rank}`;
        rookTo = `d${rank}`;
      }

      rookRect = getPieceRect(rookFrom);
    }

    if (!engine.make_move(from, to, promotion)) {
      throw new Error(`The engine produced an illegal move: ${move}`);
    }

    const newFen = getFen();

    recordMove(move, newFen);

    requestAnimationFrame(() => {
      animatePiece(from, to, movingPieceRect);

      if (isCastling) {
        animatePiece(rookFrom, rookTo, rookRect);
      }
    });

    setStatus("Engine ready", "ready");
  } catch (error) {
    showFenError(error.message);
    console.error(error);
    setStatus("Engine error", "error");
  } finally {
    engineThinking = false;
  }
}

// Board refresh

function refresh() {
  legalMoves = getLegalMoves();

  renderBoard(
      engine.is_check(),
      engine.is_checkmate(),
      engine.is_draw()
  );

  fenInput.value = currentFen;

  updateMoveList();
  updateControls();
  updateEvaluation()

  const side = parseFen(currentFen).fields[1] === "w"
      ? "White"
      : "Black";

  const turnPill = document.querySelector("#turnPill");

  turnPill.textContent = `${side} to move`;

  if (engine.is_checkmate()) {
    turnPill.textContent = `${side} is checkmated`;
  } else if (engine.is_stalemate()) {
    turnPill.textContent = "Draw by stalemate";
  } else if (engine.is_insufficient_material()) {
    turnPill.textContent = "Draw by insufficient material";
  } else if (engine.is_3fold_repetition()) {
    turnPill.textContent = "Draw by three-fold repetition";
  } else if (engine.is_check()) {
    turnPill.textContent = `${side} is in check`;
  }
}

function formatPawns(centipawns) {
  const pawns = centipawns / 100;

  if (pawns > 0) return `+${pawns.toFixed(2)}`;
  if (pawns < 0) return pawns.toFixed(2);

  return "0.00";
}

const PIECE_VALUES = {
  p: 1,
  n: 3,
  b: 3,
  r: 5,
  q: 9
};

function calculateMaterial(fen) {
  const board = fen.split(" ")[0];

  let white = 0;
  let black = 0;

  for (const char of board) {
    if (char === "/" || !isNaN(Number(char))) {
      continue;
    }

    const value = PIECE_VALUES[char.toLowerCase()] ?? 0;

    if (char === char.toUpperCase()) {
      white += value;
    } else {
      black += value;
    }
  }

  return white - black;
}

function updateEvaluation() {
  const evalValue = document.getElementById("evalValue");
  const evalBar = document.getElementById("evalBar");
  const evalStatus = document.getElementById("evalStatus");
  const evalDescription = document.getElementById("evalDescription");
  const materialValue = document.getElementById("materialValue");

  try {
    // Assumes engine.get_eval() returns centipawns.
    const score = engine.get_eval();

    // Your engine uses White-relative evaluation.
    evalValue.textContent = formatPawns(score);

    // Map evaluations from -10 to +10 pawns onto the bar.
    const clampedScore = Math.max(-1000, Math.min(1000, score));
    const whitePercentage = 50 + clampedScore / 20;

    evalBar.style.width = `${whitePercentage}%`;

    evalStatus.textContent = "Ready";

    if (score > 0) {
      evalDescription.textContent = "White is better.";
    } else if (score < 0) {
      evalDescription.textContent = "Black is better.";
    } else {
      evalDescription.textContent = "The position is equal.";
    }

    evalDescription.textContent += ` Searched over ${engine.get_nodes()} positions.`;

    // Calculate material from the current FEN.
    const material = calculateMaterial(getFen());

    if (material > 0) {
      materialValue.textContent = `White +${material}`;
    } else if (material < 0) {
      materialValue.textContent = `Black +${Math.abs(material)}`;
    } else {
      materialValue.textContent = "Equal";
    }
  } catch (error) {
    evalValue.textContent = "--";
    evalBar.style.width = "50%";
    evalStatus.textContent = "Unavailable";
    evalDescription.textContent = "Could not evaluate this position.";
    materialValue.textContent = "--";

    console.error("Evaluation failed:", error);
  }
}

function updateMoveList() {
  const list = document.querySelector("#moveList");

  list.replaceChildren();

  const moves = history.slice(1);

  if (!moves.length) {
    const empty = document.createElement("div");

    empty.className = "empty-state";
    empty.textContent = "Your moves will appear here.";

    list.append(empty);
    return;
  }

  for (let i = 0; i < moves.length; i += 2) {
    const row = document.createElement("div");
    row.className = "move-row";

    const number = document.createElement("span");
    number.className = "move-number";
    number.textContent = `${i / 2 + 1}.`;

    row.append(number);

    for (let offset = 0; offset < 2; offset++) {
      const item = moves[i + offset];

      const button = document.createElement("button");

      button.className =
          `move-cell ${cursor === i + offset + 1 ? "active" : ""}`;

      button.textContent = item ? item.move : "";
      button.disabled = !item;

      button.addEventListener(
          "click",
          () => goTo(i + offset + 1)
      );

      row.append(button);
    }

    list.append(row);
  }

  list.scrollTop = list.scrollHeight;
}
function updateControls() {
  document.querySelector("#undoButton").disabled = cursor === 0;
  document.querySelector("#firstMove").disabled = cursor === 0;
  document.querySelector("#prevMove").disabled = cursor === 0;

  document.querySelector("#nextMove").disabled =
      cursor >= history.length - 1;

  document.querySelector("#lastMove").disabled =
      cursor >= history.length - 1;
}

// History navigation

function goTo(index) {
  if (engineThinking) return;
  if (index < 0 || index >= history.length) return;

  try {
    const target = history[index].fen;

    setPosition(target);

    cursor = index;
    selectedSquare = null;

    const move = history[index].move;

    lastMove = move
        ? [
          squareIndex(move.slice(0, 2)),
          squareIndex(move.slice(2, 4))
        ]
        : null;

    refresh();
  } catch (error) {
    showFenError(error.message);
    console.error(error);
  }
}

// FEN loading

function loadFen() {
  if (engineThinking) return;

  const fen = fenInput.value.trim();

  try {
    parseFen(fen);
    setPosition(fen);

    history = [{
      fen: currentFen,
      move: null
    }];

    cursor = 0;
    lastMove = null;
    selectedSquare = null;

    showFenError("");
    refresh();
  } catch (error) {
    showFenError(error.message || "Invalid FEN.");
  }
}

// UI event listeners

document.querySelector("#loadFenButton").addEventListener(
    "click",
    loadFen
);

document.querySelector("#startFenButton").addEventListener(
    "click",
    () => {
      fenInput.value = START_FEN;
      loadFen();
    }
);

document.querySelector("#copyFenButton").addEventListener(
    "click",
    async () => {
      try {
        await navigator.clipboard.writeText(currentFen);

        const button = document.querySelector("#copyFenButton");

        button.textContent = "Copied";

        setTimeout(() => {
          button.textContent = "Copy";
        }, 1200);
      } catch {
        fenInput.select();

        showFenError(
            "Clipboard access unavailable. Select and copy the FEN manually."
        );
      }
    }
);

document.querySelector("#undoButton").addEventListener(
    "click",
    () => goTo(Math.max(0, cursor - 1))
);

document.querySelector("#resetButton").addEventListener(
    "click",
    () => {
      fenInput.value = START_FEN;
      loadFen();
    }
);

document.querySelector("#flipButton").addEventListener(
    "click",
    () => {
      flipped = !flipped;

      renderBoard(
          engine.is_check(),
          engine.is_checkmate(),
          engine.is_draw()
      );
    }
);

document.querySelector("#firstMove").addEventListener(
    "click",
    () => goTo(0)
);

document.querySelector("#prevMove").addEventListener(
    "click",
    () => goTo(cursor - 1)
);

document.querySelector("#nextMove").addEventListener(
    "click",
    () => goTo(cursor + 1)
);

document.querySelector("#lastMove").addEventListener(
    "click",
    () => goTo(history.length - 1)
);


async function start() {
  try {
    engine = new wasm.WebEngine();
    startEngineWorker();

    const initialFen = getFen();

    if (initialFen) {
      currentFen = initialFen;
    }

    setPosition(currentFen);

    if (typeof engine.make_move !== "function") {
      throw new Error("WebEngine is missing make_move().");
    }

    if (typeof engine.play_move !== "function") {
      throw new Error("WebEngine is missing play_move().");
    }

    history = [{
      fen: currentFen,
      move: null
    }];

    cursor = 0;

    refresh();

    setStatus("Engine ready", "ready");

    console.log("WASM initialized:", wasm);
    console.log("Available exports:", Object.keys(wasm));
    console.log("WebEngine ready:", engine);
  } catch (error) {
    console.error(error);

    setStatus("Engine failed to load", "error");

    showFenError(
        error.message || "Could not initialize the WebAssembly engine."
    );
  }
}

start();
