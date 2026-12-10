import { AuthService } from "../services/auth-service.js";
import { State } from "../state.js";
import { el } from "../utils/dom.js";

export function renderSettingsPage(onLogout) {
  const wrap = el("div");
  wrap.appendChild(
    el("header", { className: "sticky-header" }, [
      el("div", { className: "page-title-bar" }, [
        el("h1", { className: "page-title", textContent: "Settings and privacy" }),
      ]),
    ])
  );

  wrap.appendChild(
    el("div", { style: "padding:16px; display:flex; flex-direction:column; gap:16px;" }, [
      el("div", { className: "side-card", style: "padding:16px;" }, [
        el("h2", { style: "font-size:17px; font-weight:800; margin-bottom:8px;", textContent: "Display" }),
        el("div", { style: "display:flex; align-items:center; justify-content:space-between;" }, [
          el("span", { textContent: State.theme === "dark" ? "Lights out (Pure Black OLED)" : "Default (Light)" }),
          el("button", {
            className: "btn-primary",
            textContent: State.theme === "dark" ? "Switch to Light" : "Switch to Dark",
            onClick: () => State.toggleTheme(),
          }),
        ]),
      ]),
      el("div", { className: "side-card", style: "padding:16px;" }, [
        el("h2", { style: "font-size:17px; font-weight:800; margin-bottom:8px;", textContent: "Account" }),
        el("div", { className: "tweet-handle", textContent: `Signed in as @${State.user?.handle || ""}` }),
        el("div", { className: "tweet-handle", textContent: `Email: ${State.user?.email || "—"}` }),
        el("div", { className: "tweet-handle", textContent: `Real-time WebSocket: ${State.wsStatus}` }),
      ]),
      el("button", {
        className: "btn-danger-outline",
        style: "width:fit-content;",
        textContent: "Log out",
        onClick: async () => {
          await AuthService.logout();
          onLogout();
        },
      }),
    ])
  );

  return wrap;
}
