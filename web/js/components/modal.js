import { clearEl, el } from "../utils/dom.js";

export function closeModal() {
  const root = document.getElementById("modal-root");
  if (root) clearEl(root);
}

export function openModal(title, contentNode) {
  const root = document.getElementById("modal-root");
  if (!root) return;
  clearEl(root);

  const onKey = (e) => {
    if (e.key === "Escape") {
      document.removeEventListener("keydown", onKey);
      closeModal();
    }
  };
  document.addEventListener("keydown", onKey);

  const backdrop = el(
    "div",
    {
      className: "modal-backdrop",
      role: "dialog",
      "aria-modal": "true",
      onClick: (e) => {
        if (e.target === backdrop) {
          document.removeEventListener("keydown", onKey);
          closeModal();
        }
      },
    },
    [
      el("div", { className: "modal-box" }, [
        el("div", { className: "modal-header" }, [
          el("button", {
            className: "icon-btn icon-btn-muted",
            "aria-label": "Close",
            textContent: "✕",
            onClick: () => {
              document.removeEventListener("keydown", onKey);
              closeModal();
            },
          }),
          el("strong", { textContent: title }),
          el("span", { style: "width:34px;" }),
        ]),
        contentNode,
      ]),
    ]
  );
  root.appendChild(backdrop);
}
