// Thin typed wrapper around the C++ engine compiled to WebAssembly.
import createGrainfall, { type GrainfallModule } from "./wasm/grainfall.mjs";

export const WIDTH = 400;
export const HEIGHT = 225;

export class Engine {
  private constructor(private readonly m: GrainfallModule) {}

  static async create(seed: number): Promise<Engine> {
    const m = await createGrainfall();
    m._gf_init(WIDTH, HEIGHT, seed >>> 0);
    return new Engine(m);
  }

  step(times = 1): void {
    this.m._gf_step(times);
  }

  /** Renders into linear memory and returns a view of the RGBA pixels (valid until the next call). */
  pixels(): Uint8ClampedArray<ArrayBuffer> {
    const ptr = this.m._gf_render();
    return new Uint8ClampedArray(this.m.HEAPU8.buffer as ArrayBuffer, ptr, WIDTH * HEIGHT * 4);
  }

  paint(x0: number, y0: number, x1: number, y1: number, radius: number, element: number, replace: boolean): void {
    this.m._gf_paint(x0, y0, x1, y1, radius, element, replace ? 1 : 0);
  }

  get(x: number, y: number): number {
    return this.m._gf_get(x, y);
  }

  clear(): void {
    this.m._gf_clear();
  }

  population(): number {
    return this.m._gf_population();
  }

  loadScene(id: number): void {
    this.m._gf_scene(id);
  }

  scenes(): string[] {
    return Array.from({ length: this.m._gf_scene_count() }, (_, i) => this.m.UTF8ToString(this.m._gf_scene_name(i)));
  }

  elements(): { id: number; name: string; color: string }[] {
    return Array.from({ length: this.m._gf_element_count() }, (_, id) => ({
      id,
      name: this.m.UTF8ToString(this.m._gf_element_name(id)),
      color: "#" + this.m._gf_element_color(id).toString(16).padStart(6, "0"),
    }));
  }

  /** Run-length encoded snapshot of the whole world. */
  save(): Uint8Array {
    const size = this.m._gf_save();
    return this.m.HEAPU8.slice(this.m._gf_buffer(), this.m._gf_buffer() + size);
  }

  load(bytes: Uint8Array): boolean {
    const ptr = this.m._gf_reserve(bytes.length);
    this.m.HEAPU8.set(bytes, ptr);
    return this.m._gf_load() === 1;
  }
}
