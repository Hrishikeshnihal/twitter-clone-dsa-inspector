import { clearEl, el } from "../utils/dom.js";

const SVG_NS = "http://www.w3.org/2000/svg";

function svgEl(tag, attrs = {}, children = []) {
  const node = document.createElementNS(SVG_NS, tag);
  for (const [k, v] of Object.entries(attrs)) {
    if (v !== undefined && v !== null) {
      node.setAttribute(k, String(v));
    }
  }
  for (const ch of children) {
    if (ch) node.appendChild(ch);
  }
  return node;
}

export function safeJsonParse(raw, fallback = null) {
  if (!raw || typeof raw !== "string") return fallback;
  try {
    return JSON.parse(raw);
  } catch {
    return fallback;
  }
}

export function renderBstVisualization(canvas, trace, stepIndex) {
  clearEl(canvas);
  const state = safeJsonParse(trace.state_after_json, { nodes: [] });
  const steps = safeJsonParse(trace.steps_json, []);
  const nodes = Array.isArray(state.nodes) ? state.nodes : [];

  if (nodes.length === 0) {
    canvas.appendChild(el("div", { className: "empty-state", textContent: "Binary Search Tree is empty." }));
    return;
  }

  const byKey = new Map();
  for (const n of nodes) byKey.set(n.key, n);
  const root = nodes.find((n) => n.is_root) || nodes[0];

  // Assign x/y coordinates using inorder slot layout
  const positions = new Map();
  let slot = 0;
  let maxDepth = 0;
  function layout(key, depth) {
    if (!key || !byKey.has(key)) return;
    const node = byKey.get(key);
    maxDepth = Math.max(maxDepth, depth);
    layout(node.left, depth + 1);
    positions.set(key, { xSlot: slot++, depth });
    layout(node.right, depth + 1);
  }
  layout(root.key, 0);

  const width = Math.max(640, slot * 130);
  const height = Math.max(250, (maxDepth + 1) * 86 + 30);
  const svg = svgEl("svg", {
    class: "bst-svg",
    viewBox: `0 0 ${width} ${height}`,
  });

  const activeSteps = steps.slice(0, stepIndex + 1);
  const visitedKeys = new Set(activeSteps.map((s) => s.key));
  const matchedKeys = new Set(activeSteps.filter((s) => s.action === "match").map((s) => s.key));
  const prunedKeys = new Set();
  for (const s of activeSteps) {
    const n = byKey.get(s.key);
    if (!n) continue;
    if (s.action === "prune_left" && n.left) prunedKeys.add(n.left);
    if (s.action === "prune_right" && n.right) prunedKeys.add(n.right);
  }
  const currentStep = activeSteps[activeSteps.length - 1] || null;

  const coord = (key) => {
    const p = positions.get(key);
    if (!p) return { x: 0, y: 0 };
    const x = ((p.xSlot + 0.5) / Math.max(1, slot)) * (width - 60) + 30;
    const y = 42 + p.depth * 82;
    return { x, y };
  };

  // Edges first
  for (const n of nodes) {
    if (!positions.has(n.key)) continue;
    const p1 = coord(n.key);
    for (const childKey of [n.left, n.right]) {
      if (childKey && positions.has(childKey)) {
        const p2 = coord(childKey);
        const isActive = visitedKeys.has(n.key) && visitedKeys.has(childKey);
        svg.appendChild(
          svgEl("line", {
            x1: p1.x,
            y1: p1.y,
            x2: p2.x,
            y2: p2.y,
            class: `bst-edge ${isActive ? "active" : ""}`,
          })
        );
      }
    }
  }

  // Nodes
  for (const n of nodes) {
    if (!positions.has(n.key)) continue;
    const { x, y } = coord(n.key);
    let cls = "bst-node-rect";
    if (matchedKeys.has(n.key)) cls += " matched";
    else if (currentStep && currentStep.key === n.key) cls += " comparing";
    else if (visitedKeys.has(n.key)) cls += " visited";
    else if (prunedKeys.has(n.key)) cls += " pruned";

    const label = n.key.length > 14 ? `${n.key.slice(0, 12)}..` : n.key;
    svg.appendChild(svgEl("rect", { x: x - 58, y: y - 19, width: 116, height: 38, class: cls }));
    const txt = svgEl("text", { x, y, class: "bst-node-label" });
    txt.textContent = `@${label}`;
    svg.appendChild(txt);
  }

  canvas.appendChild(svg);
}

export function renderBinarySearchVisualization(canvas, trace, stepIndex) {
  clearEl(canvas);
  const state = safeJsonParse(trace.state_after_json, { items: [] });
  const steps = safeJsonParse(trace.steps_json, []);
  const items = Array.isArray(state.items) ? state.items : [];
  const cur = steps[Math.min(stepIndex, Math.max(0, steps.length - 1))] || null;

  const row = el("div", { className: "viz-row" });
  for (const item of items) {
    let cls = "viz-node";
    if (cur) {
      if (item.index === cur.mid && cur.action === "match") cls += " matched";
      else if (item.index === cur.mid) cls += " highlight";
    }
    const badges = [];
    if (cur && item.index === cur.low) badges.push("LOW");
    if (cur && item.index === cur.mid) badges.push("MID");
    if (cur && item.index === cur.high) badges.push("HIGH");

    row.appendChild(
      el("div", { className: cls }, [
        badges.length > 0 ? el("span", { className: "viz-badge", textContent: badges.join(" / ") }) : null,
        el("div", { textContent: `#${item.index}`, style: "font-size:11px; color:#94a3b8;" }),
        el("div", { textContent: `@${item.handle}`, style: "font-weight:700; font-size:15px;" }),
      ])
    );
  }
  canvas.appendChild(row);
}

export function renderLinearSearchVisualization(canvas, trace, stepIndex) {
  clearEl(canvas);
  const steps = safeJsonParse(trace.steps_json, []);
  if (steps.length === 0) {
    canvas.appendChild(el("div", { className: "empty-state", textContent: "No posts scanned." }));
    return;
  }
  const list = el("div", { className: "pq-list" });
  steps.forEach((s, idx) => {
    let cls = "pq-row";
    if (idx <= stepIndex && s.matched) cls += " highlight";
    else if (idx === stepIndex) cls += " highlight";
    list.appendChild(
      el("div", { className: cls }, [
        el("div", { textContent: `Tweet #${s.id}: ${s.preview}`, style: "font-weight:600;" }),
        el("span", {
          className: "viz-badge",
          textContent: idx > stepIndex ? "Pending" : s.matched ? "MATCH" : "Skipped",
        }),
      ])
    );
  });
  canvas.appendChild(list);
}

export function renderDllVisualization(canvas, trace, stepIndex) {
  clearEl(canvas);
  const after = safeJsonParse(trace.state_after_json, {});
  const dll = after.dll || after;
  const nodes = Array.isArray(dll.nodes) ? dll.nodes : [];
  const isStackOp = trace.operation === "delete_tweet" || trace.operation === "undo_last_delete";

  const wrapper = el("div", {
    style: "display:flex; gap:24px; align-items:center; justify-content:center; flex-wrap:wrap; width:100%;",
  });

  const row = el("div", { className: "viz-row" });
  if (nodes.length === 0) {
    row.appendChild(el("div", { className: "empty-state", textContent: "Timeline Doubly Linked List is empty." }));
  } else {
    nodes.forEach((n, idx) => {
      if (idx > 0) row.appendChild(el("span", { className: "viz-arrow", textContent: "⇄" }));
      const isHead = idx === 0;
      let cls = "viz-node";
      if (trace.operation === "create_tweet" && isHead && stepIndex >= 1) cls += " matched";
      if (trace.operation === "undo_last_delete" && isHead && stepIndex >= 1) cls += " matched";
      row.appendChild(
        el("div", { className: cls }, [
          isHead ? el("span", { className: "viz-badge", textContent: "HEAD" }) : null,
          el("div", { textContent: `Tweet #${n.id} · @${n.author}`, style: "font-size:12px; color:#93c5fd; font-weight:700;" }),
          el("div", { textContent: n.preview, style: "font-size:13px; margin-top:4px;" }),
        ])
      );
    });
  }
  wrapper.appendChild(row);

  if (isStackOp) {
    const stackBox = el("div", { className: "viz-stack" }, [
      el("div", { textContent: `Undo LinkedStack (size ${after.stack_size ?? 0})`, style: "font-size:12px; color:#94a3b8; font-weight:700;" }),
      trace.operation === "delete_tweet" && after.top_tweet_id
        ? el("div", {
            className: "viz-node danger",
            textContent: `TOP -> Tweet #${after.top_tweet_id}`,
          })
        : el("div", {
            className: "viz-node matched",
            textContent: `Popped #${after.restored_tweet_id || ""}`,
          }),
    ]);
    wrapper.appendChild(stackBox);
  }

  canvas.appendChild(wrapper);
}

export function renderHashBucketVisualization(canvas, trace) {
  clearEl(canvas);
  const after = safeJsonParse(trace.state_after_json, {});
  const keys = Array.isArray(after.chain_keys) ? after.chain_keys : [];
  const row = el("div", { className: "viz-row" }, [
    el("div", { className: "viz-node highlight" }, [
      el("span", { className: "viz-badge", textContent: "HASH BUCKET" }),
      el("div", { textContent: `Bucket #${after.bucket_index ?? 0} of ${after.bucket_count ?? 16}`, style: "font-weight:800; font-size:16px;" }),
      el("div", { textContent: `Chain length: ${after.chain_length ?? keys.length}`, style: "font-size:12px; color:#94a3b8;" }),
    ]),
  ]);

  if (keys.length === 0) {
    row.appendChild(el("span", { className: "viz-arrow", textContent: "→" }));
    row.appendChild(el("div", { className: "viz-node", textContent: "Empty bucket" }));
  } else {
    for (const k of keys) {
      row.appendChild(el("span", { className: "viz-arrow", textContent: "→" }));
      row.appendChild(
        el("div", { className: k === after.inserted_key ? "viz-node matched" : "viz-node" }, [
          k === after.inserted_key ? el("span", { className: "viz-badge", textContent: "NEW" }) : null,
          el("div", { textContent: `Key: ${k}`, style: "font-weight:700;" }),
        ])
      );
    }
  }
  canvas.appendChild(row);
}

export function renderPriorityQueueVisualization(canvas, trace) {
  clearEl(canvas);
  const after = safeJsonParse(trace.state_after_json, { items: [] });
  const items = Array.isArray(after.items) ? after.items : [];
  if (items.length === 0) {
    canvas.appendChild(el("div", { className: "empty-state", textContent: "SortedPriorityQueue updated." }));
    return;
  }
  const list = el("div", { className: "pq-list" });
  for (const item of items) {
    const isHit = `#${item.tag}` === trace.sanitized_input;
    list.appendChild(
      el("div", { className: isHit ? "pq-row highlight" : "pq-row" }, [
        el("div", { textContent: `#${item.rank}  #${item.tag}`, style: "font-weight:800; font-size:16px;" }),
        el("div", { textContent: `Score ${item.score} (${item.count} posts)`, style: "color:#7dd3fc; font-weight:700;" }),
      ])
    );
  }
  canvas.appendChild(list);
}

export function renderQueueOrListVisualization(canvas, trace, stepIndex) {
  clearEl(canvas);
  const steps = safeJsonParse(trace.steps_json, []);
  const row = el("div", { className: "viz-row" });
  if (steps.length === 0) {
    row.appendChild(el("div", { className: "viz-node highlight", textContent: trace.summary || trace.operation }));
  } else {
    steps.forEach((s, idx) => {
      if (idx > 0) row.appendChild(el("span", { className: "viz-arrow", textContent: "→" }));
      row.appendChild(
        el("div", { className: idx <= stepIndex ? "viz-node matched" : "viz-node" }, [
          el("span", { className: "viz-badge", textContent: (s.step || `STEP ${idx + 1}`).toUpperCase() }),
          el("div", { textContent: s.detail || "", style: "font-size:13px;" }),
        ])
      );
    });
  }
  canvas.appendChild(row);
}

export function renderTraceVisualization(canvas, trace, stepIndex) {
  if (!trace) {
    clearEl(canvas);
    canvas.appendChild(
      el("div", {
        className: "empty-state",
        textContent: "Waiting for live Twitter/X actions (Search, Tweet, Like, Follow, Delete/Undo, DM)...",
      })
    );
    return;
  }
  if (trace.operation === "prefix_suggest") {
    renderBstVisualization(canvas, trace, stepIndex);
  } else if (trace.operation === "binary_search_user") {
    renderBinarySearchVisualization(canvas, trace, stepIndex);
  } else if (trace.operation === "linear_search_tweets") {
    renderLinearSearchVisualization(canvas, trace, stepIndex);
  } else if (
    trace.operation === "create_tweet" ||
    trace.operation === "delete_tweet" ||
    trace.operation === "undo_last_delete"
  ) {
    renderDllVisualization(canvas, trace, stepIndex);
  } else if (
    trace.operation === "like_tweet" ||
    trace.operation === "unlike_tweet" ||
    trace.operation === "create_tweet_hash"
  ) {
    renderHashBucketVisualization(canvas, trace);
  } else if (trace.operation === "trending_update") {
    renderPriorityQueueVisualization(canvas, trace);
  } else {
    renderQueueOrListVisualization(canvas, trace, stepIndex);
  }
}
