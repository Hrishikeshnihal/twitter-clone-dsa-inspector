import { closeModal, openModal } from "../components/modal.js";
import { showToast } from "../components/toast.js";
import { createAvatar } from "../components/tweet-card.js";
import { MessageService } from "../services/message-service.js";
import { State } from "../state.js";
import { clearEl, el } from "../utils/dom.js";
import { formatRelativeTime } from "../utils/format.js";
import { Icons } from "../utils/icons.js";

let selectedConvId = null;

export function renderMessagesPage() {
  const split = el("div", { className: "messages-split" });
  const listPane = el("section", { className: "messages-list-pane" });
  const chatPane = el("section", { className: "messages-chat-pane" });

  const searchIn = el("input", {
    className: "search-pill-input",
    type: "search",
    placeholder: "Search Direct Messages",
  });
  const convListEl = el("div");

  const openNewDmModal = () => {
    const handleIn = el("input", { className: "form-input", placeholder: "username (e.g. alan_turing)" });
    const errEl = el("div", { className: "form-error", style: "display:none;" });
    const form = el(
      "form",
      {
        style: "padding:16px; display:flex; flex-direction:column; gap:12px;",
        onSubmit: async (e) => {
          e.preventDefault();
          const h = handleIn.value.trim().replace(/^@/, "");
          if (!h) return;
          try {
            const res = await MessageService.createConversation(h);
            closeModal();
            await State.refreshConversations();
            selectedConvId = String(res.conversation_id);
            renderChatPane();
          } catch (err) {
            errEl.textContent = err.message || "User not found.";
            errEl.style.display = "block";
          }
        },
      },
      [
        el("div", { className: "form-field" }, [el("label", { textContent: "Recipient Username" }), handleIn]),
        errEl,
        el("button", { type: "submit", className: "btn-primary", textContent: "Start conversation" }),
      ]
    );
    openModal("New message", form);
  };

  const renderConvList = () => {
    clearEl(convListEl);
    const q = searchIn.value.trim().toLowerCase();
    const filtered = State.conversations.filter(
      (c) =>
        !q ||
        c.peer.display_name.toLowerCase().includes(q) ||
        c.peer.handle.toLowerCase().includes(q)
    );
    if (filtered.length === 0) {
      convListEl.appendChild(
        el("div", { className: "empty-state", textContent: "No conversations yet." })
      );
      return;
    }
    for (const c of filtered) {
      const active = String(c.id) === String(selectedConvId);
      convListEl.appendChild(
        el(
          "div",
          {
            className: "suggest-row",
            style: `border-bottom:1px solid var(--border); ${active ? "background:var(--surface);" : ""}`,
            onClick: async () => {
              selectedConvId = String(c.id);
              renderConvList();
              await loadAndRenderChat(c);
            },
          },
          [
            el("div", { style: "display:flex; align-items:center; gap:10px;" }, [
              createAvatar(c.peer.display_name, c.peer.handle),
              el("div", {}, [
                el("div", { className: "tweet-name", textContent: c.peer.display_name }),
                el("div", { className: "tweet-handle", textContent: `@${c.peer.handle}` }),
              ]),
            ]),
          ]
        )
      );
    }
  };

  const loadAndRenderChat = async (conv) => {
    try {
      const res = await MessageService.getMessages(conv.id);
      State.messagesByConv[String(conv.id)] = res.messages || [];
    } catch (err) {
      showToast(err.message || "Failed to load messages");
    }
    renderChatPane();
  };

  const renderChatPane = () => {
    clearEl(chatPane);
    const conv = State.conversations.find((c) => String(c.id) === String(selectedConvId));
    if (!conv) {
      chatPane.appendChild(
        el("div", { className: "empty-state", style: "margin:auto;", textContent: "Select a message or start a new conversation." })
      );
      return;
    }

    chatPane.appendChild(
      el("header", { className: "sticky-header" }, [
        el("div", { className: "page-title-bar", style: "justify-content:flex-start; gap:12px;" }, [
          createAvatar(conv.peer.display_name, conv.peer.handle, "avatar-sm"),
          el("div", {}, [
            el("div", { className: "tweet-name", textContent: conv.peer.display_name }),
            el("div", { className: "tweet-handle", textContent: `@${conv.peer.handle}` }),
          ]),
        ]),
      ])
    );

    const msgs = State.messagesByConv[String(conv.id)] || [];
    const msgList = el("div", { className: "chat-messages" });
    for (const m of msgs) {
      const isMe = State.user && m.sender_id === State.user.id;
      msgList.appendChild(
        el("div", { className: `chat-bubble ${isMe ? "me" : "peer"}` }, [
          el("div", { textContent: m.body }),
          el("div", {
            className: "chat-time",
            style: isMe ? "color:rgba(255,255,255,0.75);" : "",
            textContent: formatRelativeTime(m.sent_at_ms),
          }),
        ])
      );
    }
    chatPane.appendChild(msgList);

    const input = el("input", { className: "chat-input", placeholder: "Start a new message" });
    const sendBtn = el("button", { className: "icon-btn", "aria-label": "Send message" }, [Icons.send()]);
    let sending = false;

    const doSend = async () => {
      const body = input.value.trim();
      if (!body || sending) return;
      sending = true;
      sendBtn.disabled = true;
      try {
        const res = await MessageService.sendMessage(conv.id, body);
        input.value = "";
        if (res.message) {
          const cid = String(conv.id);
          const list = State.messagesByConv[cid] || [];
          if (!list.some((x) => x.id === res.message.id)) {
            State.messagesByConv[cid] = [...list, res.message];
          }
          renderChatPane();
        }
      } catch (err) {
        showToast(err.message || "Failed to send message");
      } finally {
        sending = false;
        sendBtn.disabled = false;
      }
    };

    sendBtn.addEventListener("click", doSend);
    input.addEventListener("keydown", (e) => {
      if (e.key === "Enter") doSend();
    });

    chatPane.appendChild(el("div", { className: "chat-composer" }, [input, sendBtn]));
    setTimeout(() => {
      msgList.scrollTop = msgList.scrollHeight;
    }, 0);
  };

  searchIn.addEventListener("input", renderConvList);

  listPane.appendChild(
    el("header", { className: "sticky-header" }, [
      el("div", { className: "page-title-bar" }, [
        el("h1", { className: "page-title", textContent: "Messages" }),
        el(
          "button",
          { className: "icon-btn", title: "New message", onClick: openNewDmModal },
          [Icons.messages(false)]
        ),
      ]),
      el("div", { style: "padding:0 14px 10px;" }, [searchIn]),
    ])
  );
  listPane.appendChild(convListEl);

  renderConvList();
  renderChatPane();

  split.appendChild(listPane);
  split.appendChild(chatPane);
  return split;
}
