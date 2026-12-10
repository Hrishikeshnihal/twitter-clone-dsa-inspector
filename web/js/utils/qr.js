// Self-contained, offline QR Code (Model 2, Byte mode, ECC Level L) SVG generator.
// Zero external CDNs or network requests.

const EXP = new Uint8Array(512);
const LOG = new Uint8Array(256);
(() => {
  let x = 1;
  for (let i = 0; i < 255; i++) {
    EXP[i] = x;
    LOG[x] = i;
    x <<= 1;
    if (x & 0x100) x ^= 0x11d;
  }
  for (let i = 255; i < 512; i++) EXP[i] = EXP[i - 255];
})();

function gfMul(a, b) {
  if (a === 0 || b === 0) return 0;
  return EXP[LOG[a] + LOG[b]];
}

function rsPoly(ecCount) {
  let poly = [1];
  for (let i = 0; i < ecCount; i++) {
    const next = new Array(poly.length + 1).fill(0);
    const factor = EXP[i];
    for (let j = 0; j < poly.length; j++) {
      next[j] ^= poly[j];
      next[j + 1] ^= gfMul(poly[j], factor);
    }
    poly = next;
  }
  return poly;
}

function rsEncode(data, ecCount) {
  const gen = rsPoly(ecCount);
  const res = new Uint8Array(data.length + ecCount);
  res.set(data);
  for (let i = 0; i < data.length; i++) {
    const coef = res[i];
    if (coef !== 0) {
      for (let j = 0; j < gen.length; j++) {
        res[i + j] ^= gfMul(gen[j], coef);
      }
    }
  }
  return res.slice(data.length);
}

// Versions 1..6 (ECC-L): [size, dataCodewords, ecCodewordsPerBlock, alignmentCenter]
const VERSIONS = [
  null,
  [21, 19, 7, []],
  [25, 34, 10, [6, 18]],
  [29, 55, 15, [6, 22]],
  [33, 80, 20, [6, 26]],
  [37, 108, 26, [6, 30]],
  [41, 136, 18, [6, 34]], // 2 blocks of 68 data + 18 ec
];

function chooseVersion(byteLen) {
  for (let v = 1; v < VERSIONS.length; v++) {
    const cap = VERSIONS[v][1];
    // 4 bits mode + 8 bits length + data + 4 bits terminator
    if (byteLen + 2 <= cap) return v;
  }
  throw new Error("QR payload too long");
}

function encodeBytes(text, version) {
  const bytes = new TextEncoder().encode(text);
  const totalData = VERSIONS[version][1];
  const bits = [];
  const pushBits = (val, len) => {
    for (let i = len - 1; i >= 0; i--) bits.push((val >> i) & 1);
  };
  pushBits(0b0100, 4); // Byte mode
  pushBits(bytes.length, 8);
  for (const b of bytes) pushBits(b, 8);
  pushBits(0, Math.min(4, totalData * 8 - bits.length));
  while (bits.length % 8 !== 0) bits.push(0);

  const codewords = [];
  for (let i = 0; i < bits.length; i += 8) {
    let byte = 0;
    for (let b = 0; b < 8; b++) byte = (byte << 1) | bits[i + b];
    codewords.push(byte);
  }
  const pads = [0xec, 0x11];
  let p = 0;
  while (codewords.length < totalData) {
    codewords.push(pads[p % 2]);
    p++;
  }

  const ecCount = VERSIONS[version][2];
  if (version === 6) {
    const b1 = new Uint8Array(codewords.slice(0, 68));
    const b2 = new Uint8Array(codewords.slice(68, 136));
    const ec1 = rsEncode(b1, ecCount);
    const ec2 = rsEncode(b2, ecCount);
    const out = [];
    for (let i = 0; i < 68; i++) {
      out.push(b1[i], b2[i]);
    }
    for (let i = 0; i < ecCount; i++) {
      out.push(ec1[i], ec2[i]);
    }
    return out;
  }
  const ec = rsEncode(new Uint8Array(codewords), ecCount);
  return [...codewords, ...ec];
}

function buildMatrix(text) {
  const version = chooseVersion(new TextEncoder().encode(text).length);
  const [size, , , align] = VERSIONS[version];
  const grid = Array.from({ length: size }, () => new Int8Array(size).fill(-1));
  const reserved = Array.from({ length: size }, () => new Uint8Array(size));

  const setModule = (r, c, val, isFunc = true) => {
    if (r < 0 || r >= size || c < 0 || c >= size) return;
    grid[r][c] = val ? 1 : 0;
    if (isFunc) reserved[r][c] = 1;
  };

  const drawFinder = (top, left) => {
    for (let r = -1; r <= 7; r++) {
      for (let c = -1; c <= 7; c++) {
        const rr = top + r;
        const cc = left + c;
        if (rr < 0 || rr >= size || cc < 0 || cc >= size) continue;
        const inBorder = r === 0 || r === 6 || c === 0 || c === 6;
        const inCore = r >= 2 && r <= 4 && c >= 2 && c <= 4;
        const isDark = r >= 0 && r <= 6 && c >= 0 && c <= 6 && (inBorder || inCore);
        setModule(rr, cc, isDark, true);
      }
    }
  };

  drawFinder(0, 0);
  drawFinder(0, size - 7);
  drawFinder(size - 7, 0);

  // Timing patterns
  for (let i = 8; i < size - 8; i++) {
    setModule(6, i, i % 2 === 0, true);
    setModule(i, 6, i % 2 === 0, true);
  }

  // Alignment pattern (version >= 2)
  if (align.length === 2) {
    const cr = align[1];
    const cc = align[1];
    for (let r = -2; r <= 2; r++) {
      for (let c = -2; c <= 2; c++) {
        const isDark = Math.abs(r) === 2 || Math.abs(c) === 2 || (r === 0 && c === 0);
        setModule(cr + r, cc + c, isDark, true);
      }
    }
  }

  // Dark module
  setModule(4 * version + 9, 8, true, true);

  // Reserve format info
  for (let i = 0; i < 9; i++) {
    if (i !== 6) {
      reserved[8][i] = 1;
      reserved[i][8] = 1;
    }
  }
  for (let i = 0; i < 8; i++) {
    reserved[8][size - 1 - i] = 1;
    reserved[size - 1 - i][8] = 1;
  }

  // Place data bits
  const allBytes = encodeBytes(text, version);
  let bitIdx = 0;
  let up = true;
  for (let col = size - 1; col >= 1; col -= 2) {
    if (col === 6) col--;
    for (let step = 0; step < size; step++) {
      const r = up ? size - 1 - step : step;
      for (let dx = 0; dx < 2; dx++) {
        const c = col - dx;
        if (!reserved[r][c]) {
          const byte = allBytes[Math.floor(bitIdx / 8)] ?? 0;
          const bit = (byte >> (7 - (bitIdx % 8))) & 1;
          const masked = ((r + c) % 2 === 0) ? bit ^ 1 : bit; // Mask 0
          grid[r][c] = masked;
          bitIdx++;
        }
      }
    }
    up = !up;
  }

  // Format bits for ECC Level L (01) + Mask 0 (000) => 0x77C4 (15 bits with BCH)
  const fmt = 0x77c4;
  for (let i = 0; i <= 5; i++) setModule(8, i, (fmt >> (14 - i)) & 1, true);
  setModule(8, 7, (fmt >> 8) & 1, true);
  setModule(8, 8, (fmt >> 7) & 1, true);
  setModule(7, 8, (fmt >> 6) & 1, true);
  for (let i = 0; i <= 5; i++) setModule(5 - i, 8, (fmt >> i) & 1, true);
  for (let i = 0; i < 7; i++) setModule(size - 1 - i, 8, (fmt >> (14 - i)) & 1, true);
  for (let i = 0; i < 8; i++) setModule(8, size - 8 + i, (fmt >> (7 - i)) & 1, true);

  return grid;
}

export function createQrSvg(text, pxSize = 220) {
  const grid = buildMatrix(text);
  const n = grid.length;
  const quiet = 3;
  const total = n + quiet * 2;
  const ns = "http://www.w3.org/2000/svg";
  const svg = document.createElementNS(ns, "svg");
  svg.setAttribute("viewBox", `0 0 ${total} ${total}`);
  svg.setAttribute("width", String(pxSize));
  svg.setAttribute("height", String(pxSize));
  svg.setAttribute("role", "img");
  svg.setAttribute("aria-label", `QR code for ${text}`);

  const bg = document.createElementNS(ns, "rect");
  bg.setAttribute("width", String(total));
  bg.setAttribute("height", String(total));
  bg.setAttribute("fill", "#ffffff");
  svg.appendChild(bg);

  let d = "";
  for (let r = 0; r < n; r++) {
    for (let c = 0; c < n; c++) {
      if (grid[r][c] === 1) {
        d += `M${c + quiet},${r + quiet}h1v1h-1z`;
      }
    }
  }
  const path = document.createElementNS(ns, "path");
  path.setAttribute("d", d);
  path.setAttribute("fill", "#000000");
  svg.appendChild(path);
  return svg;
}
