import { CONFIG } from "../config.js";
import { clearEl, el } from "../utils/dom.js";
import { openAlgorithmLabModal } from "./lab-modal.js";
import { renderTraceVisualization, safeJsonParse } from "./renderers.js";

const KEY_TOKEN = "xclone_insp_token";
const KEY_INSP = "xclone_insp_key";
const MAX_GROUPS = 30;

const TECH_META = {
  prefix_suggest: {
    file: "backend/include/structures/trees/binary_search_tree.hpp",
    why: "Keeps usernames alphabetically ordered in O(h) without introducing an out-of-syllabus Trie.",
    snippet: `if (node->key >= prefix) prefix_search_rec(node->left, ...);\nif (node->key.compare(0, prefix.size(), prefix) == 0) out.push_back(node);\nif (prefix.empty() || node->key.compare(0, prefix.size(), prefix) <= 0)\n  prefix_search_rec(node->right, ...);`,
  },
  binary_search_user: {
    file: "backend/include/algorithms/searching/search_algorithms.hpp",
    why: "Halves the sorted DynamicArray search space per comparison in O(log n) vs O(n) linear scan.",
    snippet: `size_t mid = lo + (hi - lo) / 2;\nint cmp = compare(arr[mid], key);\nif (cmp == 0) return {true, mid, comparisons};`,
  },
  linear_search_tweets: {
    file: "backend/src/twitter_engine.cpp",
    why: "Full-text substring matching across arbitrary tweet bodies requires scanning each post sequentially.",
    snippet: `for (size_t i = 0; i < all.size(); ++i) {\n  ++agg.comparisons;\n  if (hay.find(needle) != std::string::npos) matches.push_back(all[i]);\n}`,
  },
  create_tweet: {
    file: "backend/include/structures/linked_lists/doubly_linked_list.hpp",
    why: "O(1) head insertion keeps newest tweets first without shifting existing elements like an array.",
    snippet: `auto* node = timeline_dll_.insert_head(tweet);`,
  },
  create_tweet_hash: {
    file: "backend/include/structures/hashing/hash_table_chaining.hpp",
    why: "Indexes the tweet ID in O(1) average time so likes, replies, and deletes never scan the timeline.",
    snippet: `tweet_node_by_id_.insert_or_assign(tweet.id, node, &hstats);`,
  },
  unlike_tweet: {
    file: "backend/include/structures/hashing/hash_table_chaining.hpp",
    why: "Removes the user+tweet composite key directly from its hash bucket in O(1) average time.",
    snippet: `likes_index_.remove(composite_pair_key(user_id, tweet_id));`,
  },
  unfollow_user: {
    file: "backend/include/structures/linked_lists/singly_linked_list.hpp",
    why: "Removes the follow edge from the Hash Table and unlinks the handle from both SinglyLinkedLists.",
    snippet: `follow_edges_index_.remove(key);\n(*f_list)->remove_first_if([&](int64_t id) { return id == followee_id; });`,
  },
  deliver_notification: {
    file: "backend/include/structures/queues/linear_queue.hpp",
    why: "LinearQueue delivers notifications strictly FIFO in the order actions occurred.",
    snippet: `out_notification = pending_notifications_.dequeue();\n(*list_ptr)->push_front(out_notification);`,
  },
  delete_tweet: {
    file: "backend/include/structures/stacks/linked_stack.hpp",
    why: "DoublyLinkedList unlinks in O(1) and LinkedStack saves the deleted post LIFO for instant Undo.",
    snippet: `(*stack_ptr)->push(undo_entry);\ntweet_node_by_id_.remove(tweet_id);\ntimeline_dll_.remove_node(node);`,
  },
  undo_last_delete: {
    file: "backend/include/structures/stacks/linked_stack.hpp",
    why: "LinkedStack pops the most recently deleted post in O(1) and restores it to the DLL head.",
    snippet: `const auto entry = (*stack_ptr)->pop();\nauto* node = timeline_dll_.insert_head(entry.tweet);`,
  },
  like_tweet: {
    file: "backend/include/structures/hashing/hash_table_chaining.hpp",
    why: "FNV-1a hashing + Separate Chaining checks duplicates and stores likes in O(1) average time.",
    snippet: `const std::string key = composite_pair_key(user_id, tweet_id);\nif (!likes_index_.insert_unique(key, true)) return false;`,
  },
  trending_update: {
    file: "backend/include/structures/queues/priority_queue.hpp",
    why: "SortedPriorityQueue maintains hashtags ordered by recency-weighted engagement score.",
    snippet: `scored.score = rec.count * (10.0 / (1.0 + age_hours));\npq.enqueue(scored);`,
  },
  follow_user: {
    file: "backend/include/structures/linked_lists/singly_linked_list.hpp",
    why: "HashTable prevents duplicate edges in O(1); SinglyLinkedLists store followers & following.",
    snippet: `if (!follow_edges_index_.insert_unique(key, true)) return false;\n(*f_list)->push_back(followee_id);\n(*r_list)->push_back(follower_id);`,
  },
  send_direct_message: {
    file: "backend/include/structures/queues/linked_queue.hpp",
    why: "LinkedQueue preserves FIFO message delivery order while SinglyLinkedList stores history.",
    snippet: `pending_messages_.enqueue(msg);\ndeliver_next_message(delivered);`,
  },
};

const state = {
  token: sessionStorage.getItem(KEY_TOKEN) || "",
  inspectorKey: sessionStorage.getItem(KEY_INSP) || "",
  wsConnected: false,
  followLive: true,
  paused: false,
  speed: 1,
  showTech: false,
  accountFilter: "ALL",
  accounts: new Set(),
  groups: [],
  groupIndex: -1,
  stageIndex: 0,
  stepIndex: 0,
  playbackTimer: null,
  lastSeq: 0,
  seqGapNote: "",
};

let ws = null;
const root = document.getElementById("inspector-root");

function visibleGroups() {
  if (state.accountFilter === "ALL") return state.groups;
  return state.groups.filter((g) => g.actor_handle === state.accountFilter);
}

function currentGroup() {
  const list = visibleGroups();
  if (state.groupIndex < 0 || state.groupIndex >= list.length) return null;
  return list[state.groupIndex];
}

function currentTrace() {
  const grp = currentGroup();
  if (!grp || state.stageIndex < 0 || state.stageIndex >= grp.stages.length) return null;
  return grp.stages[state.stageIndex];
}

function traceSteps(trace) {
  const steps = safeJsonParse(trace?.steps_json, []);
  return Array.isArray(steps) ? steps : [];
}

function stopPlayback() {
  if (state.playbackTimer) {
    clearTimeout(state.playbackTimer);
    state.playbackTimer = null;
  }
}

function startPlayback() {
  stopPlayback();
  const grp = currentGroup();
  const trace = currentTrace();
  if (!grp || !trace || state.paused) return;

  const scheduleNext = () => {
    if (state.paused) return;
    const activeGrp = currentGroup();
    const activeTrace = currentTrace();
    if (!activeGrp || !activeTrace) return;
    const steps = traceSteps(activeTrace);

    if (state.stepIndex < steps.length - 1) {
      state.playbackTimer = setTimeout(() => {
        if (state.paused) return;
        state.stepIndex += 1;
        renderStageOnly();
        scheduleNext();
      }, Math.round(850 / state.speed));
    } else if (state.stageIndex < activeGrp.stages.length - 1) {
      // Give audience extra time to absorb the completed stage before advancing
      state.playbackTimer = setTimeout(() => {
        if (state.paused) return;
        state.stageIndex += 1;
        state.stepIndex = 0;
        render();
        scheduleNext();
      }, Math.round(1400 / state.speed));
    }
  };
  scheduleNext();
}

function pushTrace(trace, autoplay = true) {
  if (!trace || typeof trace !== "object") return;
  if (state.lastSeq > 0 && trace.seq > state.lastSeq + 1) {
    state.seqGapNote = `Sequence jump observed: #${state.lastSeq} -> #${trace.seq}`;
  }
  if (trace.seq) state.lastSeq = Math.max(state.lastSeq, trace.seq);

  if (trace.is_interactive === false && state.followLive && state.groups.length > 0) {
    return;
  }
  if (trace.actor_handle) state.accounts.add(trace.actor_handle);

  const opId = trace.operation_id || trace.seq;
  let grp = state.groups.find((g) => g.operation_id === opId);
  if (grp) {
    if (grp.stages.some((s) => s.seq === trace.seq)) return;
    grp.stages.push(trace);
    if (!grp.actor_handle && trace.actor_handle) grp.actor_handle = trace.actor_handle;
  } else {
    grp = {
      operation_id: opId,
      actor_handle: trace.actor_handle || "",
      stages: [trace],
    };
    state.groups.push(grp);
    if (state.groups.length > MAX_GROUPS) state.groups.shift();
  }

  if (state.accountFilter !== "ALL" && grp.actor_handle !== state.accountFilter) {
    return;
  }

  const list = visibleGroups();
  if (autoplay && state.followLive && !state.paused && list.length > 0) {
    if (state.groupIndex !== list.length - 1) {
      state.groupIndex = list.length - 1;
      state.stageIndex = 0;
      state.stepIndex = 0;
    }
    render();
    startPlayback();
  } else if (autoplay) {
    render();
  }
}

function connectWs() {
  if (!state.token || !state.inspectorKey) return;
  if (ws) {
    try { ws.close(); } catch {}
  }
  ws = new WebSocket(CONFIG.getWsUrl("/ws/v1/stream"));

  ws.addEventListener("message", (evt) => {
    let msg;
    try { msg = JSON.parse(evt.data); } catch { return; }

    if (msg.event === "auth_required") {
      ws.send(
        JSON.stringify({
          type: "auth",
          token: state.token,
          channels: ["dsa"],
          inspector_key: state.inspectorKey,
        })
      );
    } else if (msg.event === "authenticated") {
      state.wsConnected = Boolean(msg.dsa_authorized);
      if (!state.wsConnected) {
        sessionStorage.removeItem(KEY_INSP);
        state.inspectorKey = "";
      }
      render();
      if (state.wsConnected) loadRecentTraces();
    } else if (msg.event === "dsa_operation" && msg.data) {
      pushTrace(msg.data, true);
    }
  });

  ws.addEventListener("close", () => {
    state.wsConnected = false;
    render();
    if (state.token && state.inspectorKey) {
      setTimeout(connectWs, 2500);
    }
  });
}

async function loadRecentTraces() {
  try {
    const res = await fetch(`${CONFIG.API_BASE_URL}/api/v1/dsa/events`, {
      headers: { "X-Inspector-Key": state.inspectorKey },
    });
    if (!res.ok) return;
    const data = await res.json();
    const list = (data.events || []).filter((e) => e.is_interactive !== false);
    if (list.length > 0 && state.groups.length === 0) {
      for (const ev of list) pushTrace(ev, false);
      const vis = visibleGroups();
      state.groupIndex = vis.length - 1;
      state.stageIndex = 0;
      const steps = traceSteps(currentTrace());
      state.stepIndex = Math.max(0, steps.length - 1);
      render();
    }
  } catch {}
}

function renderAuthScreen(errorMsg = "") {
  clearEl(root);
  const defaultServer =
    CONFIG.API_BASE_URL || (CONFIG.isRemoteHosted() ? "http://127.0.0.1:8080" : "");
  const serverIn = el("input", {
    className: "insp-input",
    type: "url",
    placeholder: "Backend URL (leave blank for same-origin, or http://127.0.0.1:8080)",
    value: defaultServer,
  });
  const emailIn = el("input", { className: "insp-input", type: "email", placeholder: "Demo email (e.g. ada@zeal.edu)", value: "ada@zeal.edu" });
  const passIn = el("input", { className: "insp-input", type: "password", placeholder: "Password" });
  const keyIn = el("input", { className: "insp-input", type: "password", placeholder: "Inspector Access Key (XCLONE_INSPECTOR_KEY)" });
  const errEl = el("div", { textContent: errorMsg, style: "color:#f4212e; font-size:13px;" });
  const submitBtn = el("button", { className: "insp-btn active", textContent: "Connect Live Inspector", type: "submit" });

  const form = el(
    "form",
    {
      className: "insp-auth-wrap",
      onSubmit: async (e) => {
        e.preventDefault();
        errEl.textContent = "";
        submitBtn.disabled = true;
        try {
          CONFIG.setApiBaseUrl(serverIn.value);
          const loginRes = await fetch(`${CONFIG.API_BASE_URL}/api/v1/auth/login`, {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify({ email: emailIn.value.trim(), password: passIn.value }),
          });
          const loginData = await loginRes.json();
          if (!loginRes.ok || !loginData.token) throw new Error(loginData.error || "Sign in failed.");
          const inspKey = keyIn.value.trim();
          const checkRes = await fetch(`${CONFIG.API_BASE_URL}/api/v1/dsa/overview`, { headers: { "X-Inspector-Key": inspKey } });
          if (!checkRes.ok) throw new Error("Invalid Inspector Access Key (HTTP 403).");

          state.token = loginData.token;
          state.inspectorKey = inspKey;
          sessionStorage.setItem(KEY_TOKEN, state.token);
          sessionStorage.setItem(KEY_INSP, state.inspectorKey);
          connectWs();
        } catch (err) {
          errEl.textContent = err.message || "Connection failed.";
          submitBtn.disabled = false;
        }
      },
    },
    [
      el("h1", { textContent: "Live C++ DSA Inspector", style: "font-size:22px; font-weight:800;" }),
      el("p", {
        textContent: "Watch real C++ data structures execute live as users interact with Twitter/X on Android or Web.",
        style: "color:#94a3b8; font-size:14px;",
      }),
      CONFIG.isRemoteHosted() || CONFIG.API_BASE_URL ? serverIn : null,
      emailIn,
      passIn,
      keyIn,
      errEl,
      submitBtn,
    ]
  );
  root.appendChild(form);
}

let stageCanvasRef = null;
let stageStepBannerRef = null;

function renderStageOnly() {
  const trace = currentTrace();
  if (!stageCanvasRef) return;
  renderTraceVisualization(stageCanvasRef, trace, state.stepIndex);
  if (stageStepBannerRef) {
    const steps = traceSteps(trace);
    const cur = steps[state.stepIndex];
    if (cur) {
      const msg =
        cur.reason ||
        cur.detail ||
        cur.action ||
        (cur.preview !== undefined
          ? `Checking post #${cur.id}: "${cur.preview}" — ${cur.matched ? "MATCH!" : "No match, moving to next post."}`
          : "Step executed");
      stageStepBannerRef.textContent = `Step ${state.stepIndex + 1} of ${steps.length}: ${msg}`;
    } else {
      stageStepBannerRef.textContent = trace
        ? trace.summary || "Operation completed."
        : "Perform an action on Twitter (Android or Web) to watch C++ process it live.";
    }
  }
}

function legendDot(color, label) {
  return el("span", { className: "legend-item" }, [
    el("span", { className: "legend-dot", style: `background:${color};` }),
    el("span", { textContent: label }),
  ]);
}

function render() {
  if (!state.token || !state.inspectorKey) {
    renderAuthScreen();
    return;
  }
  clearEl(root);
  const visList = visibleGroups();
  const grp = currentGroup();
  const trace = currentTrace();
  const steps = traceSteps(trace);

  const shell = el("div", { className: "insp-shell" });

  const accountSelect = el(
    "select",
    {
      className: "insp-select",
      "aria-label": "Filter by demonstration account",
      onChange: (e) => {
        state.accountFilter = e.target.value;
        const filtered = visibleGroups();
        state.groupIndex = filtered.length - 1;
        state.stageIndex = 0;
        state.stepIndex = 0;
        render();
      },
    },
    [
      el("option", { value: "ALL", textContent: "All Accounts", selected: state.accountFilter === "ALL" }),
      ...[...state.accounts].map((h) =>
        el("option", { value: h, textContent: `@${h}`, selected: state.accountFilter === h })
      ),
    ]
  );

  const statusText = !state.wsConnected
    ? "DISCONNECTED"
    : state.paused
    ? "PAUSED"
    : state.followLive
    ? "FOLLOWING LIVE"
    : "RECORDED PLAYBACK";

  shell.appendChild(
    el("div", { className: "insp-topbar" }, [
      el("div", { className: "insp-brand" }, [
        el("span", { textContent: "Live C++ DSA Visualizer" }),
        el("span", { className: `insp-live-pill ${state.paused || !state.followLive || !state.wsConnected ? "paused" : ""}` }, [
          el("span", { className: "insp-live-dot" }),
          statusText,
        ]),
      ]),
      el("div", { className: "insp-controls" }, [
        accountSelect,
        el("button", {
          className: `insp-btn ${state.followLive ? "active" : ""}`,
          textContent: "Follow Live",
          onClick: () => {
            state.followLive = !state.followLive;
            if (state.followLive && visList.length > 0) {
              state.groupIndex = visList.length - 1;
              state.stageIndex = 0;
            }
            render();
          },
        }),
        el("button", {
          className: "insp-btn",
          textContent: state.paused ? "Play" : "Pause",
          onClick: () => {
            state.paused = !state.paused;
            if (!state.paused) startPlayback();
            else stopPlayback();
            render();
          },
        }),
        el("button", {
          className: "insp-btn",
          textContent: "Replay",
          disabled: !grp,
          onClick: () => {
            state.paused = false;
            state.stageIndex = 0;
            state.stepIndex = 0;
            render();
            startPlayback();
          },
        }),
        el("button", {
          className: "insp-btn",
          textContent: "◀ Prev Op",
          disabled: state.groupIndex <= 0,
          onClick: () => {
            state.followLive = false;
            stopPlayback();
            state.groupIndex -= 1;
            state.stageIndex = 0;
            state.stepIndex = Math.max(0, traceSteps(currentTrace()).length - 1);
            render();
          },
        }),
        el("button", {
          className: "insp-btn",
          textContent: "Next Op ▶",
          disabled: state.groupIndex >= visList.length - 1,
          onClick: () => {
            stopPlayback();
            state.groupIndex += 1;
            state.stageIndex = 0;
            state.stepIndex = 0;
            render();
            startPlayback();
          },
        }),
        el("button", {
          className: "insp-btn",
          textContent: "Step -",
          disabled: !trace || state.stepIndex <= 0,
          onClick: () => {
            state.paused = true;
            stopPlayback();
            state.stepIndex -= 1;
            render();
          },
        }),
        el("button", {
          className: "insp-btn",
          textContent: "Step +",
          disabled: !trace || state.stepIndex >= steps.length - 1,
          onClick: () => {
            state.paused = true;
            stopPlayback();
            state.stepIndex += 1;
            render();
          },
        }),
        el("button", {
          className: "insp-btn",
          textContent: `Speed: ${state.speed}x`,
          onClick: () => {
            state.speed = state.speed === 1 ? 0.5 : state.speed === 0.5 ? 2 : 1;
            render();
            if (!state.paused) startPlayback();
          },
        }),
        el("button", {
          className: "insp-btn",
          textContent: "Algorithm Lab",
          onClick: () => openAlgorithmLabModal(state.inspectorKey, state.token),
        }),
        el("button", {
          className: "insp-btn",
          textContent: "Fullscreen",
          onClick: () => {
            if (!document.fullscreenElement) document.documentElement.requestFullscreen?.();
            else document.exitFullscreen?.();
          },
        }),
      ]),
    ])
  );

  // 1. WHAT THE USER JUST DID
  const firstStage = grp ? grp.stages[0] : null;
  shell.appendChild(
    el("section", { className: "insp-action-card" }, [
      el("div", {}, [
        el("div", { className: "insp-kicker", textContent: "1. WHAT THE USER JUST DID" }),
        el("div", {
          className: "insp-action-title",
          textContent: firstStage ? (firstStage.user_action || firstStage.summary) : "Waiting for user action on Android or Web...",
        }),
      ]),
      firstStage && firstStage.sanitized_input
        ? el("div", { className: "insp-input-badge", textContent: `Input: ${firstStage.sanitized_input}` })
        : null,
    ])
  );

  // 2. WHAT HAPPENED INSIDE C++
  stageStepBannerRef = el("div", { className: "insp-step-banner" });
  stageCanvasRef = el("div", { className: "insp-canvas" });

  const stagesBar =
    grp && grp.stages.length > 1
      ? el(
          "div",
          { className: "insp-stages-bar" },
          grp.stages.map((st, idx) =>
            el("button", {
              className: `insp-stage-pill ${idx === state.stageIndex ? "active" : ""}`,
              textContent: `Stage ${idx + 1}: ${st.structure_name}`,
              onClick: () => {
                stopPlayback();
                state.stageIndex = idx;
                state.stepIndex = 0;
                render();
              },
            })
          )
        )
      : null;

  shell.appendChild(
    el("section", { className: "insp-stage" }, [
      el("div", { className: "insp-stage-header" }, [
        el("div", {}, [
          el("div", { className: "insp-kicker", textContent: "2. WHAT HAPPENED INSIDE C++" }),
          el("div", {
            className: "insp-structure-title",
            textContent: trace ? `${trace.structure_name} · ${trace.algorithm}` : "Standby",
          }),
        ]),
        el("div", { className: "insp-legend" }, [
          legendDot("#1d9bf0", "Active"),
          legendDot("#f59e0b", "Comparing"),
          legendDot("#00ba7c", "Match / Inserted"),
          legendDot("#f4212e", "Deleted / Failed"),
          legendDot("#64748b", "Skipped"),
        ]),
      ]),
      stagesBar,
      stageStepBannerRef,
      stageCanvasRef,
    ])
  );

  // 3. WHY THIS DATA STRUCTURE IS USEFUL
  shell.appendChild(
    el("section", { className: "insp-result-card" }, [
      el("div", {}, [
        el("div", { className: "insp-kicker", textContent: "RESULT" }),
        el("div", {
          className: "insp-result-text",
          textContent: trace ? (trace.result_summary || trace.snapshot_after || "Done") : "—",
        }),
      ]),
      el("div", {}, [
        el("div", { className: "insp-kicker", textContent: "3. WHY THIS DATA STRUCTURE IS USEFUL" }),
        el("div", {
          className: "insp-explain-text",
          textContent: trace
            ? (trace.plain_explanation || trace.summary)
            : "Use Twitter normally on Android or Web to watch live C++ data structures execute.",
        }),
      ]),
      el("button", {
        className: "insp-btn",
        textContent: state.showTech ? "Hide Faculty Technical Mode" : "Technical Faculty Mode",
        onClick: () => {
          state.showTech = !state.showTech;
          render();
        },
      }),
    ])
  );

  if (state.showTech && trace) {
    const meta = TECH_META[trace.operation] || {};
    shell.appendChild(
      el("div", { className: "insp-tech-drawer" }, [
        el("div", { textContent: `Structure: ${trace.structure_name}` }),
        el("div", { textContent: `Syllabus: ${trace.syllabus_unit}` }),
        el("div", { textContent: `Complexity: Time ${trace.time_complexity} | Space ${trace.space_complexity}` }),
        el("div", { textContent: `Counts: ${trace.comparisons} comparisons, ${trace.nodes_visited} nodes, ${trace.pointer_changes} ptr changes` }),
        el("div", { textContent: `Duration: ${(Number(trace.duration_ns || 0) / 1000).toFixed(2)} us (${trace.duration_ns} ns)` }),
        meta.file ? el("div", { textContent: `Source: ${meta.file}` }) : null,
        meta.why ? el("div", { style: "grid-column:1 / -1; color:#e2e8f0;", textContent: `Why chosen: ${meta.why}` }) : null,
        meta.snippet ? el("pre", { className: "insp-snippet", textContent: meta.snippet }) : null,
      ])
    );
  }

  root.appendChild(shell);
  renderStageOnly();
}

render();
if (state.token && state.inspectorKey) {
  connectWs();
}
