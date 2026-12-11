/* Reads the player's own MX Bikes ui.pkz in the browser (nothing is uploaded) and turns it into preview assets:
 *   img[name]     -> blob URL of the sprite (TGA decoded to PNG)
 *   fonts[name]   -> { meta: {name,size,w,h,glyphs}, url: blob URL of the white alpha atlas }   (main, chat, data)
 *   strings[lang] -> { textid(lowercase): text }
 * ui.pkz is a regular ZIP (stored or deflate). Same formats as tools/Convert-MxbUiAssets.ps1.
 */
(function () {
  "use strict";

  async function inflateRaw(bytes) {
    const ds = new DecompressionStream("deflate-raw");
    const stream = new Blob([bytes]).stream().pipeThrough(ds);
    return new Uint8Array(await new Response(stream).arrayBuffer());
  }

  // ---- ZIP (central directory)
  async function readZip(buf) {
    const v = new DataView(buf), u8 = new Uint8Array(buf), entries = [];
    let eocd = -1;
    for (let i = buf.byteLength - 22; i >= Math.max(0, buf.byteLength - 70000); i--) if (v.getUint32(i, true) === 0x06054b50) { eocd = i; break; }
    if (eocd < 0) throw new Error("not a ZIP/PKZ file");
    let n = v.getUint16(eocd + 10, true), p = v.getUint32(eocd + 16, true);
    const dec = new TextDecoder("latin1");
    for (let k = 0; k < n; k++) {
      if (v.getUint32(p, true) !== 0x02014b50) break;
      const method = v.getUint16(p + 10, true), csize = v.getUint32(p + 20, true);
      const nlen = v.getUint16(p + 28, true), xlen = v.getUint16(p + 30, true), clen = v.getUint16(p + 32, true);
      const local = v.getUint32(p + 42, true);
      const name = dec.decode(u8.subarray(p + 46, p + 46 + nlen));
      entries.push({ name, method, csize, local });
      p += 46 + nlen + xlen + clen;
    }
    return {
      entries,
      async read(e) {
        const ln = v.getUint16(e.local + 26, true), lx = v.getUint16(e.local + 28, true);
        const data = u8.subarray(e.local + 30 + ln + lx, e.local + 30 + ln + lx + e.csize);
        if (e.method === 0) return data;
        if (e.method === 8) return inflateRaw(data);
        throw new Error("unsupported compression " + e.method + " in " + e.name);
      }
    };
  }

  // ---- TGA (types 2/3 uncompressed, 10/11 RLE; 8/24/32 bit)
  function decodeTga(b) {
    const idLen = b[0], cmType = b[1], type = b[2];
    const cmLen = b[5] | (b[6] << 8), cmBits = b[7];
    const w = b[12] | (b[13] << 8), h = b[14] | (b[15] << 8), bpp = b[16], desc = b[17];
    if (cmType !== 0 || ![2, 3, 10, 11].includes(type)) throw new Error("TGA type " + type + " not supported");
    const bytesPP = bpp >> 3, rle = type >= 9, gray = type === 3 || type === 11;
    let p = 18 + idLen + (cmType ? cmLen * (cmBits >> 3) : 0);
    const out = new Uint8ClampedArray(w * h * 4), px = new Uint8Array(4);
    const readPx = () => {
      if (gray) { px[0] = px[1] = px[2] = b[p]; px[3] = bytesPP > 1 ? b[p + 1] : 255; }
      else { px[2] = b[p]; px[1] = b[p + 1]; px[0] = b[p + 2]; px[3] = bytesPP === 4 ? b[p + 3] : 255; }
      p += bytesPP;
    };
    const topDown = (desc & 0x20) !== 0;
    let i = 0;
    const put = () => { const x = i % w, y = Math.floor(i / w), row = topDown ? y : h - 1 - y, o = (row * w + x) * 4;
                        out[o] = px[0]; out[o + 1] = px[1]; out[o + 2] = px[2]; out[o + 3] = px[3]; i++; };
    while (i < w * h) {
      if (!rle) { readPx(); put(); continue; }
      const c = b[p++], count = (c & 0x7f) + 1;
      if (c & 0x80) { readPx(); for (let k = 0; k < count && i < w * h; k++) put(); }
      else for (let k = 0; k < count && i < w * h; k++) { readPx(); put(); }
    }
    return new ImageData(out, w, h);
  }
  function imageDataToUrl(img) {
    const c = document.createElement("canvas"); c.width = img.width; c.height = img.height;
    c.getContext("2d").putImageData(img, 0, 0);
    return new Promise(res => c.toBlob(bl => res(URL.createObjectURL(bl)), "image/png"));
  }

  // ---- FNT: "FNT\0", name[0x104], int size, 256 x 10 ints {exists, left, width, right, x1, x2, y1, y2, a, b},
  //           int kerncount, kerncount x 8 bytes, int w, int h, int len, len bytes (8 byte header + raw deflate, 8-bit alpha)
  async function decodeFnt(b) {
    const v = new DataView(b.buffer, b.byteOffset, b.byteLength);
    if (String.fromCharCode(b[0], b[1], b[2]) !== "FNT") throw new Error("not a FNT file");
    let name = ""; for (let k = 4; k < 4 + 0x104 && b[k]; k++) name += String.fromCharCode(b[k]);
    let o = 4 + 0x104;
    const size = v.getInt32(o, true); o += 4;
    const glyphs = {};
    for (let c = 0; c < 256; c++) {
      const q = o + c * 40;
      if (v.getInt32(q, true)) { const g = []; for (let k = 1; k <= 7; k++) g.push(v.getInt32(q + k * 4, true)); glyphs[c] = g; }
    }
    o += 256 * 40;
    const kc = v.getInt32(o, true); o += 4 + kc * 8;
    const w = v.getInt32(o, true), h = v.getInt32(o + 4, true), len = v.getInt32(o + 8, true); o += 12;
    const alpha = await inflateRaw(b.subarray(o + 8, o + len));
    const rgba = new Uint8ClampedArray(w * h * 4);
    for (let k = 0; k < w * h; k++) { rgba[k * 4] = rgba[k * 4 + 1] = rgba[k * 4 + 2] = 255; rgba[k * 4 + 3] = alpha[k]; }
    return { meta: { name, size, w, h, glyphs }, url: await imageDataToUrl(new ImageData(rgba, w, h)) };
  }

  function decodeStr(bytes) {
    const lines = new TextDecoder("windows-1252").decode(bytes).split(/\r?\n/), map = {};
    for (let k = 0; k + 1 < lines.length; k += 2) { const id = lines[k].trim(); if (id) map[id.toLowerCase()] = lines[k + 1]; }
    return map;
  }

  async function load(file, progress) {
    const zip = await readZip(await file.arrayBuffer());
    const assets = { img: {}, fonts: {}, strings: {} };
    let done = 0;
    for (const e of zip.entries) {
      const base = e.name.split(/[\\/]/).pop(), lower = base.toLowerCase(), stem = lower.replace(/\.[^.]+$/, "");
      try {
        if (lower.endsWith(".tga") && !lower.startsWith("splash")) assets.img[stem] = await imageDataToUrl(decodeTga(await zip.read(e)));
        else if (lower.endsWith(".fnt")) assets.fonts[stem] = await decodeFnt(await zip.read(e));
        else if (lower.endsWith(".str")) assets.strings[stem] = decodeStr(await zip.read(e));
      } catch (err) { console.warn("pkz:", base, err); }
      if (progress && ++done % 20 === 0) progress(done, zip.entries.length);
    }
    return assets;
  }

  window.MXBPkz = { load };
})();
