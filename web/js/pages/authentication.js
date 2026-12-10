import { CONFIG } from "../config.js";
import { AuthService } from "../services/auth-service.js";
import { State } from "../state.js";
import { el } from "../utils/dom.js";
import { Icons } from "../utils/icons.js";
import { closeModal, openModal } from "../components/modal.js";

function openLoginModal(onAuthenticated) {
  const emailIn = el("input", { className: "form-input", type: "email", placeholder: "Email", required: true });
  const passIn = el("input", { className: "form-input", type: "password", placeholder: "Password", required: true });
  const toggleBtn = el("button", {
    type: "button",
    className: "btn-outline",
    style: "padding: 4px 10px; font-size: 12px;",
    textContent: "Show",
    onClick: () => {
      const hidden = passIn.type === "password";
      passIn.type = hidden ? "text" : "password";
      toggleBtn.textContent = hidden ? "Hide" : "Show";
    },
  });
  const errEl = el("div", { className: "form-error", style: "display:none;" });
  const submitBtn = el("button", { type: "submit", className: "btn-inverted", style: "height:44px;", textContent: "Sign in" });

  let busy = false;
  const form = el(
    "form",
    {
      style: "padding: 20px; display:flex; flex-direction:column; gap:14px;",
      onSubmit: async (e) => {
        e.preventDefault();
        if (busy) return;
        errEl.style.display = "none";
        if (!emailIn.value.includes("@")) {
          errEl.textContent = "Enter a valid email address.";
          errEl.style.display = "block";
          return;
        }
        if (passIn.value.length < 8) {
          errEl.textContent = "Password must be at least 8 characters.";
          errEl.style.display = "block";
          return;
        }
        busy = true;
        submitBtn.disabled = true;
        submitBtn.textContent = "Signing in...";
        try {
          const user = await AuthService.login({
            email: emailIn.value.trim(),
            password: passIn.value,
          });
          closeModal();
          State.setUser(user);
          await onAuthenticated();
        } catch (err) {
          errEl.textContent = err.message || "Sign in failed.";
          errEl.style.display = "block";
        } finally {
          busy = false;
          submitBtn.disabled = false;
          submitBtn.textContent = "Sign in";
        }
      },
    },
    [
      el("h2", { style: "font-size:22px; font-weight:800;", textContent: "Sign in to X" }),
      el("div", { className: "form-field" }, [el("label", { textContent: "Email" }), emailIn]),
      el("div", { className: "form-field" }, [
        el("div", { style: "display:flex; justify-content:space-between; align-items:center;" }, [
          el("label", { textContent: "Password" }),
          toggleBtn,
        ]),
        passIn,
      ]),
      errEl,
      submitBtn,
    ]
  );

  openModal("Sign in", form);
}

function openRegisterModal(onAuthenticated) {
  const nameIn = el("input", { className: "form-input", type: "text", placeholder: "Display name", required: true });
  const handleIn = el("input", { className: "form-input", type: "text", placeholder: "username (3-15 chars)", required: true });
  const emailIn = el("input", { className: "form-input", type: "email", placeholder: "Email", required: true });
  const passIn = el("input", { className: "form-input", type: "password", placeholder: "Password (min 8 chars)", required: true });
  const toggleBtn = el("button", {
    type: "button",
    className: "btn-outline",
    style: "padding: 4px 10px; font-size: 12px;",
    textContent: "Show",
    onClick: () => {
      const hidden = passIn.type === "password";
      passIn.type = hidden ? "text" : "password";
      toggleBtn.textContent = hidden ? "Hide" : "Show";
    },
  });
  const errEl = el("div", { className: "form-error", style: "display:none;" });
  const submitBtn = el("button", { type: "submit", className: "btn-primary", style: "height:44px;", textContent: "Create account" });

  let busy = false;
  const form = el(
    "form",
    {
      style: "padding: 20px; display:flex; flex-direction:column; gap:12px;",
      onSubmit: async (e) => {
        e.preventDefault();
        if (busy) return;
        errEl.style.display = "none";
        const cleanHandle = handleIn.value.trim().replace(/^@/, "");
        if (!/^[a-zA-Z0-9_]{3,15}$/.test(cleanHandle)) {
          errEl.textContent = "Username must be 3-15 letters, numbers, or underscores.";
          errEl.style.display = "block";
          return;
        }
        if (passIn.value.length < 8) {
          errEl.textContent = "Password must be at least 8 characters.";
          errEl.style.display = "block";
          return;
        }
        busy = true;
        submitBtn.disabled = true;
        submitBtn.textContent = "Creating account...";
        try {
          const user = await AuthService.register({
            displayName: nameIn.value.trim(),
            handle: cleanHandle,
            email: emailIn.value.trim(),
            password: passIn.value,
          });
          closeModal();
          State.setUser(user);
          await onAuthenticated();
        } catch (err) {
          errEl.textContent = err.message || "Registration failed.";
          errEl.style.display = "block";
        } finally {
          busy = false;
          submitBtn.disabled = false;
          submitBtn.textContent = "Create account";
        }
      },
    },
    [
      el("h2", { style: "font-size:22px; font-weight:800;", textContent: "Create your account" }),
      el("div", { className: "edu-notice", textContent: "Educational X clone for Zeal College DSA Exhibition. Create a separate demo account — never enter real X credentials." }),
      el("div", { className: "form-field" }, [el("label", { textContent: "Name" }), nameIn]),
      el("div", { className: "form-field" }, [el("label", { textContent: "Username" }), handleIn]),
      el("div", { className: "form-field" }, [el("label", { textContent: "Email" }), emailIn]),
      el("div", { className: "form-field" }, [
        el("div", { style: "display:flex; justify-content:space-between; align-items:center;" }, [
          el("label", { textContent: "Password" }),
          toggleBtn,
        ]),
        passIn,
      ]),
      errEl,
      submitBtn,
    ]
  );

  openModal("Create account", form);
}

export function renderAuthPage(onAuthenticated) {
  const showServerBox = CONFIG.isRemoteHosted() || Boolean(CONFIG.API_BASE_URL);
  const serverIn = el("input", {
    className: "form-input",
    type: "url",
    placeholder: "C++ Backend URL (e.g. http://127.0.0.1:8080 or https://...trycloudflare.com)",
    value: CONFIG.API_BASE_URL || "http://127.0.0.1:8080",
    style: "flex:1;",
  });
  if (CONFIG.isRemoteHosted() && !CONFIG.API_BASE_URL) {
    CONFIG.setApiBaseUrl("http://127.0.0.1:8080");
  }
  const serverStatus = el("div", {
    style: "font-size:12px; color:var(--text-secondary);",
    textContent: `Backend: ${CONFIG.API_BASE_URL || window.location.origin}`,
  });

  return el("main", { className: "auth-page" }, [
    el("div", { className: "auth-logo-col", style: "display:grid; place-items:center;" }, [Icons.xLogo(260)]),
    el("div", { className: "auth-card" }, [
      el("h1", { className: "auth-headline", textContent: "Happening now" }),
      el("h2", { className: "auth-sub", textContent: "Join today." }),
      el("div", {
        className: "edu-notice",
        textContent:
          "Unofficial educational Twitter/X clone powered by our C++17 Data Structures engine & SQLite. Do not enter real X credentials.",
      }),
      showServerBox
        ? el("div", { style: "display:flex; flex-direction:column; gap:6px; margin-bottom:10px;" }, [
            el("div", { style: "display:flex; gap:8px;" }, [
              serverIn,
              el("button", {
                type: "button",
                className: "btn-outline",
                style: "padding:0 14px; font-size:13px;",
                textContent: "Set",
                onClick: () => {
                  const saved = CONFIG.setApiBaseUrl(serverIn.value);
                  serverStatus.textContent = `Backend: ${saved || window.location.origin}`;
                },
              }),
            ]),
            serverStatus,
          ])
        : null,
      el("button", {
        className: "btn-primary",
        style: "height:44px; font-size:15px;",
        textContent: "Create account",
        onClick: () => openRegisterModal(onAuthenticated),
      }),
      el("div", { style: "margin-top:16px; font-weight:700; font-size:16px;", textContent: "Already have an account?" }),
      el("button", {
        className: "btn-outline",
        style: "height:44px; color:var(--x-blue); font-size:15px;",
        textContent: "Sign in",
        onClick: () => openLoginModal(onAuthenticated),
      }),
    ]),
  ]);
}
