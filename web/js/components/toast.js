import { clearEl, el } from "../utils/dom.js";

let timer = null;

export function showToast(message, actionLabel = null, onAction = null) {
  const root = document.getElementById("toast-root");
  if (!root) return;
  clearEl(root);
  if (timer) clearTimeout(timer);

  const banner = el("div", { className: "toast-banner", role: "status" }, [
    el("span", { textContent: message }),
  ]);

  if (actionLabel && onAction) {
    banner.appendChild(
      el("button", {
        className: "btn-inverted",
        style: "padding: 4px 12px; font-size: 13px;",
        textContent: actionLabel,
        onClick: () => {
          clearEl(root);
          onAction();
        },
      })
    );
  }

  root.appendChild(banner);
  timer = setTimeout(() => clearEl(root), 4500);
}
