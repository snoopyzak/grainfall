// Worlds travel inside the URL: RLE snapshot -> deflate -> base64url.

async function pipe(bytes: Uint8Array, stream: CompressionStream | DecompressionStream): Promise<Uint8Array> {
  const out = new Response(new Blob([bytes as Uint8Array<ArrayBuffer>]).stream().pipeThrough(stream));
  return new Uint8Array(await out.arrayBuffer());
}

function toBase64Url(bytes: Uint8Array): string {
  let s = "";
  for (let i = 0; i < bytes.length; i += 0x8000) s += String.fromCharCode(...bytes.subarray(i, i + 0x8000));
  return btoa(s).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
}

function fromBase64Url(text: string): Uint8Array {
  const b64 = text.replace(/-/g, "+").replace(/_/g, "/");
  const bin = atob(b64 + "=".repeat((4 - (b64.length % 4)) % 4));
  return Uint8Array.from(bin, (c) => c.charCodeAt(0));
}

export async function encodeWorld(snapshot: Uint8Array): Promise<string> {
  return toBase64Url(await pipe(snapshot, new CompressionStream("deflate-raw")));
}

export async function decodeWorld(text: string): Promise<Uint8Array | null> {
  try {
    return await pipe(fromBase64Url(text), new DecompressionStream("deflate-raw"));
  } catch {
    return null;
  }
}
