// Types for the Emscripten module built by `make wasm` (see wasm/bindings.cpp).
export interface GrainfallModule {
  HEAPU8: Uint8Array;
  HEAPU32: Uint32Array;
  UTF8ToString(ptr: number): string;
  _gf_init(width: number, height: number, seed: number): void;
  _gf_step(times: number): void;
  _gf_render(): number;
  _gf_paint(x0: number, y0: number, x1: number, y1: number, radius: number, element: number, replace: number): void;
  _gf_get(x: number, y: number): number;
  _gf_clear(): void;
  _gf_population(): number;
  _gf_scene(id: number): void;
  _gf_scene_count(): number;
  _gf_scene_name(id: number): number;
  _gf_element_count(): number;
  _gf_element_name(e: number): number;
  _gf_element_color(e: number): number;
  _gf_save(): number;
  _gf_reserve(size: number): number;
  _gf_buffer(): number;
  _gf_load(): number;
}
export default function createGrainfall(options?: object): Promise<GrainfallModule>;
