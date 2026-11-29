// Paints a 1024-byte frame to a canvas. Integer scale; optional OLED look
// (pixel gaps + tint). The look is cosmetic: the framebuffer stays the truth.
export const TINTS = {white:'#e8f4ff', blue:'#7cc4ff', amber:'#ffb23f', green:'#8dffb0'};
export function paint(canvas, frame, {scale = 4, grid = true, tint = 'white', glow = false} = {}) {
  const w = 128 * scale, h = 64 * scale;
  if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
  const ctx = canvas.getContext('2d');
  ctx.fillStyle = '#000'; ctx.fillRect(0, 0, w, h);
  ctx.fillStyle = TINTS[tint] || tint;
  if (glow) { ctx.shadowColor = ctx.fillStyle; ctx.shadowBlur = scale * 1.2; }
  const gap = grid && scale >= 4 ? Math.max(1, Math.round(scale / 6)) : 0, s = scale - gap;
  for (let y = 0; y < 64; y++) { const row = (y >> 3) * 128, bit = y & 7;
    for (let x = 0; x < 128; x++) if ((frame[row + x] >> bit) & 1) ctx.fillRect(x * scale, y * scale, s, s); }
  ctx.shadowBlur = 0;
}
