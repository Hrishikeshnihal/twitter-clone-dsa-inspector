import { clearEl, el } from "./utils/dom.js";
import { createQrSvg } from "./utils/qr.js";

const root = document.getElementById("exhibition-root");

async function loadExhibitionPage() {
  clearEl(root);
  root.appendChild(el("div", { className: "exh-shell", textContent: "Loading exhibition server info..." }));

  let health = null;
  try {
    const res = await fetch("/health");
    health = await res.json();
  } catch {
    health = {
      status: "offline",
      college: "Zeal College of Engineering and Research, Pune",
      project: "Twitter/X Clone & Live C++ DSA Inspector",
      exhibition_url: location.origin,
      users: 0,
      tweets: 0,
    };
  }

  const baseUrl = health.exhibition_url || location.origin;
  const webUrl = `${baseUrl}/`;
  const appConnectUrl = `xclone://connect?url=${encodeURIComponent(baseUrl)}`;

  clearEl(root);
  const shell = el("div", { className: "exh-shell" });

  shell.appendChild(
    el("header", { className: "exh-header" }, [
      el("div", {}, [
        el("div", { className: "exh-college", textContent: health.college || "Zeal College of Engineering and Research, Pune" }),
        el("h1", { className: "exh-title", textContent: health.project || "Twitter/X Clone & Live C++ DSA Inspector" }),
      ]),
      el("div", {
        className: "exh-status-pill",
        textContent:
          health.status === "ok"
            ? `SERVER ONLINE · ${health.users ?? 0} Users · ${health.tweets ?? 0} Posts`
            : "SERVER OFFLINE",
      }),
    ])
  );

  shell.appendChild(
    el("section", { className: "exh-url-bar" }, [
      el("div", {}, [
        el("div", { style: "font-size:12px; color:#94a3b8; font-weight:700;", textContent: "LOCAL EXHIBITION SERVER ADDRESS" }),
        el("div", { className: "exh-url-val", textContent: baseUrl }),
      ]),
      el("a", { className: "exh-btn", href: "/", textContent: "Open Twitter/X Website" }),
    ])
  );

  shell.appendChild(
    el("section", { className: "exh-grid" }, [
      el("div", { className: "exh-qr-card" }, [
        el("h2", { style: "font-size:18px; font-weight:800;", textContent: "1. Scan to Open Twitter/X Website" }),
        el("div", { className: "exh-qr-box" }, [createQrSvg(webUrl, 220)]),
        el("div", { style: "font-size:13px; color:#94a3b8;", textContent: webUrl }),
        el("p", {
          style: "font-size:14px; color:#cbd5e1;",
          textContent: "Scan with your phone camera, register a demonstration account, and post, like, or search to trigger live C++ DSA traces.",
        }),
      ]),
      el("div", { className: "exh-qr-card" }, [
        el("h2", { style: "font-size:18px; font-weight:800;", textContent: "2. Scan / Paste for Flutter Android App" }),
        el("div", { className: "exh-qr-box" }, [createQrSvg(appConnectUrl, 220)]),
        el("div", { style: "font-size:12px; color:#94a3b8; word-break:break-all;", textContent: appConnectUrl }),
        el("p", {
          style: "font-size:14px; color:#cbd5e1;",
          textContent: "In the Android app, tap Server Setup -> Auto-Discover on Wi-Fi or Connect via QR Link. Never contains passwords or inspector keys.",
        }),
      ]),
    ])
  );

  shell.appendChild(
    el("section", { className: "exh-steps" }, [
      el("h2", { style: "font-size:17px; font-weight:800; color:#fff;", textContent: "Visitor Instructions (Internet-Independent)" }),
      el("div", { textContent: "1. Connect your phone to the same trusted exhibition Wi-Fi or laptop hotspot." }),
      el("div", { textContent: "2. Scan the Website QR code (no internet required) and create a separate demonstration account — never enter real X credentials." }),
      el("div", { textContent: "3. Search usernames, post tweets with hashtags, like, or delete posts and watch the projector screen's Live C++ DSA Inspector." }),
      el("div", {
        style: "font-size:13px; color:#94a3b8;",
        textContent: "Note: The Live DSA Inspector (/inspector.html) is protected separately for faculty & operators.",
      }),
    ])
  );

  root.appendChild(shell);
}

loadExhibitionPage();
