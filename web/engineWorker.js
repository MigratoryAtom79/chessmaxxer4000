import createChessEngine from "./chessmaxxer4000web.js";

const wasmPromise = createChessEngine();

self.onmessage = async (event) => {
  const { id, fen } = event.data ?? {};

  try {
    const wasm = await wasmPromise;
    const engine = new wasm.WebEngine();

    if (!engine.set_position(fen)) {
      throw new Error("The engine rejected this FEN position.");
    }

    const beforeFen = engine.get_position();

    engine.play_move();

    const afterFen = engine.get_position();

    if (afterFen === beforeFen) {
      throw new Error("The engine did not change the position.");
    }

    self.postMessage({ id, beforeFen, afterFen });
  } catch (error) {
    self.postMessage({
      id,
      error: error?.message || String(error)
    });
  }
};
