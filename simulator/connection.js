// Transport only: no musical state, lock resolution or optimistic edits.
export function connectPanel(render, releaseInputs) {
  let session = crypto.randomUUID(), online = false, generation = 0;
  let chain = Promise.resolve(), pending = 0;
  const status = document.querySelector('#connection');
  function disconnected(message) {
    generation++; session = crypto.randomUUID(); online = false;
    status.textContent = message; status.dataset.online = 'false';
    releaseInputs(); render(null);
  }
  async function request(op, event, epoch) {
    if (epoch !== generation) return;
    try {
      const response = await fetch(`/api/${op}`, {
        method: 'POST', headers: {'Content-Type': 'application/json'},
        body: JSON.stringify({session, event}), signal: AbortSignal.timeout(4000)
      });
      if (!response.ok) throw new Error(`bridge ${response.status}`);
      const body = await response.json();
      if (epoch !== generation) return;
      online = true; status.textContent = body.snapshot.audio ? 'Connected · live audio' : 'Connected · SILENT TEST';
      status.dataset.online = 'true'; render(body.snapshot);
    } catch (error) {
      if (epoch === generation) {
        console.error('Panel request/render failed', error);
        disconnected(`Disconnected · ${error.message} · reconnecting`);
      }
    }
  }
  function enqueue(op, event) {
    const epoch = generation;
    if (++pending > 100) { pending--; disconnected('Disconnected · input overflow'); return; }
    chain = chain.then(() => request(op, event, epoch)).finally(() => pending--);
  }
  window.addEventListener('controller-input', ({detail}) => {
    if (online && !detail.cancelled && ['button', 'encoder'].includes(detail.type)) enqueue('input', detail);
  });
  window.addEventListener('controller-release', () => { if (online) enqueue('release'); });
  window.addEventListener('pagehide', () => {
    navigator.sendBeacon('/api/release', new Blob([JSON.stringify({session})], {type:'application/json'}));
  });
  // A single ordered request stream; no stale edit retry on reconnect.
  setInterval(() => { if (!pending) enqueue('snapshot'); }, 100);
  enqueue('snapshot');
}
