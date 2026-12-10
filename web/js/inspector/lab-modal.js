import { clearEl, el } from "../utils/dom.js";

export function openAlgorithmLabModal(inspectorKey, bearerToken) {
  const backdrop = el("div", {
    className: "insp-modal-backdrop",
    onClick: (e) => {
      if (e.target === backdrop) backdrop.remove();
    },
  });

  const outBox = el("div", {
    style: "display:flex; flex-direction:column; gap:8px;",
    textContent: "Choose a comparison benchmark to run on the live C++ engine.",
  });

  const runCompare = async (endpoint, body = {}) => {
    clearEl(outBox);
    outBox.appendChild(el("div", { textContent: "Running C++ benchmark..." }));
    try {
      const res = await fetch(endpoint, {
        method: "POST",
        headers: {
          "Content-Type": "application/json",
          Authorization: `Bearer ${bearerToken}`,
          "X-Inspector-Key": inspectorKey,
        },
        body: JSON.stringify(body),
      });
      const data = await res.json();
      if (!res.ok) throw new Error(data.error || `HTTP ${res.status}`);
      clearEl(outBox);
      if (Array.isArray(data.results)) {
        for (const r of data.results) {
          outBox.appendChild(
            el("div", { className: "pq-row" }, [
              el("strong", { textContent: r.algorithm || "Algorithm" }),
              el("span", {
                textContent: `${r.comparisons ?? 0} cmp · ${(Number(r.duration_ns || 0) / 1000).toFixed(2)} us · ${r.time_avg || ""}`,
              }),
            ])
          );
        }
      } else {
        outBox.appendChild(el("pre", { textContent: JSON.stringify(data, null, 2) }));
      }
    } catch (err) {
      clearEl(outBox);
      outBox.appendChild(el("div", { textContent: `Error: ${err.message}`, style: "color:#f4212e;" }));
    }
  };

  const card = el("div", { className: "insp-modal-card" }, [
    el("div", { style: "display:flex; justify-content:space-between; align-items:center;" }, [
      el("h2", { textContent: "C++ Algorithm Comparison Lab", style: "font-size:18px; font-weight:800;" }),
      el("button", { className: "insp-btn", textContent: "Close", onClick: () => backdrop.remove() }),
    ]),
    el("div", { className: "insp-controls" }, [
      el("button", {
        className: "insp-btn",
        textContent: "Compare Sorting (5 Algos)",
        onClick: () => runCompare("/api/v1/dsa/compare/sorting"),
      }),
      el("button", {
        className: "insp-btn",
        textContent: "Compare Searching (Linear vs Binary)",
        onClick: () => runCompare("/api/v1/dsa/compare/searching", { handle: "alan_turing" }),
      }),
      el("button", {
        className: "insp-btn",
        textContent: "Compare Hashing (Chaining vs Linear Probing)",
        onClick: () => runCompare("/api/v1/dsa/compare/hashing"),
      }),
    ]),
    outBox,
  ]);

  backdrop.appendChild(card);
  document.body.appendChild(backdrop);
}
