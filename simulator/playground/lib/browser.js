// Two-column browser window shared by the SEQ page presets and the LFO destination list (the "preset browser" pattern):
// folders (sections) on the left, that folder's items on the right, one scrollbar over the whole list.
// Opens while the control turns; with pick = true (encoder pushed) the arrows move the cursor, YES confirms, NO leaves.
import {pixel, rect, vdots, idiv, textP, textPWidth} from './fb.js';

const SB = 5;   // scrollbar width
/** Inverted picker-style scrollbar: checkerboard track, hollow outlined thumb (2x tall). */
export function listScrollbar(fb, x, y, w, h, count, cursor, visible) {
  for (let j = 0; j < h; j++) for (let i = 1; i < w - 1; i++) if ((i + j) & 1) pixel(fb, x + i, y + j, 1);
  const th = count <= visible ? h : Math.min(h, Math.max(14, idiv(2 * h * visible, count))), t = count <= visible ? 0 : idiv((h - th) * cursor, count - 1);
  rect(fb, x, y + t, w, th, 0); rect(fb, x, y + t, w, 1, 1); rect(fb, x, y + t + th - 1, w, 1, 1); rect(fb, x, y + t, 1, th, 1); rect(fb, x + w - 1, y + t, 1, th, 1);
}

/** st = {title, folders: string[], items: string[] (current folder), widest (widest item over all folders), fi, li, col (0 folders, 1 items),
 *  pick, count (items in the whole list), cursor (position in the whole list)}. Full screen height, left edge line only. */
export function columnsOverlay(fb, st) {
  const pitch = 9, top = 10, rows = idiv(64 - top, pitch);
  let fw = 0; for (const f of st.folders) fw = Math.max(fw, textPWidth(f, 1)); fw += 4;
  const pw = st.widest + 4, right = 128 - SB - 2, x0 = Math.max(20, right - pw - 4 - fw - 3), fx = x0 + 3, px = fx + fw + 4;
  rect(fb, x0 - 1, 0, 129 - x0, 64, 0); rect(fb, x0, 0, 1, 64, 1);
  textP(fb, fx, 2, st.pick ? 'PICK ' + st.title : st.title, 1, 1);
  for (let i = 0; i < right - 1 - fx; i += 2) pixel(fb, fx + i, 8, 1);   // stops short of the scrollbar
  vdots(fb, px - 3, top, 64 - top);
  const column = (items, cur, x, w, active) => {
    const first = Math.max(0, Math.min(cur - (rows >> 1), items.length - rows));
    for (let r = 0; r < rows && first + r < items.length; r++) {
      const k = first + r, ry = top + r * pitch + 1, on = k === cur;
      if (on && active) { rect(fb, x - 1, ry, w, 7, 1); textP(fb, x + 1, ry + 1, items[k], 0, 1); }
      else { textP(fb, x + 1, ry + 1, items[k], 1, 1); if (on) { rect(fb, x - 1, ry - 1, w, 1, 1); rect(fb, x - 1, ry + 7, w, 1, 1); } }   // inactive column: bracketed
    }
  };
  column(st.folders, st.fi, fx, fw, st.col === 0 || !st.pick);
  column(st.items, st.li, px, right - px, st.col === 1 || !st.pick);
  listScrollbar(fb, 128 - SB, 0, SB, 64, st.count, st.cursor, rows);
}
