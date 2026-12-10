const SVG_NS = "http://www.w3.org/2000/svg";

function svgIcon(paths, size = 20, filled = false, extraClass = "") {
  const svg = document.createElementNS(SVG_NS, "svg");
  svg.setAttribute("viewBox", "0 0 24 24");
  svg.setAttribute("width", String(size));
  svg.setAttribute("height", String(size));
  svg.setAttribute("aria-hidden", "true");
  if (extraClass) svg.setAttribute("class", extraClass);
  for (const d of paths) {
    const p = document.createElementNS(SVG_NS, "path");
    p.setAttribute("d", d);
    if (filled) {
      p.setAttribute("fill", "currentColor");
    } else {
      p.setAttribute("fill", "none");
      p.setAttribute("stroke", "currentColor");
      p.setAttribute("stroke-width", "1.9");
      p.setAttribute("stroke-linecap", "round");
      p.setAttribute("stroke-linejoin", "round");
    }
    svg.appendChild(p);
  }
  return svg;
}

export const Icons = {
  xLogo: (size = 28) =>
    svgIcon(
      ["M18.244 2.25h3.308l-7.227 8.26 8.502 11.24H16.17l-5.214-6.817L4.99 21.75H1.68l7.73-8.835L1.254 2.25H8.08l4.713 6.231zm-1.161 17.52h1.833L7.084 4.126H5.117z"],
      size,
      true
    ),
  home: (active = false) =>
    svgIcon(
      ["M3 10.5L12 3l9 7.5V20a1 1 0 0 1-1 1h-5.5v-6h-5v6H4a1 1 0 0 1-1-1z"],
      24,
      active
    ),
  explore: () =>
    svgIcon(["M11 4a7 7 0 1 0 0 14 7 7 0 0 0 0-14z", "M20 20l-4.2-4.2"], 24, false),
  notifications: (active = false) =>
    svgIcon(
      ["M18 8a6 6 0 1 0-12 0c0 7-3 9-3 9h18s-3-2-3-9", "M13.73 21a2 2 0 0 1-3.46 0"],
      24,
      active
    ),
  messages: (active = false) =>
    svgIcon(
      ["M4 5h16a1 1 0 0 1 1 1v12a1 1 0 0 1-1 1H4a1 1 0 0 1-1-1V6a1 1 0 0 1 1-1z", "M3 6l9 7 9-7"],
      24,
      active
    ),
  bookmarks: (active = false) =>
    svgIcon(["M6 3h12a1 1 0 0 1 1 1v17l-7-4-7 4V4a1 1 0 0 1 1-1z"], 24, active),
  profile: (active = false) =>
    svgIcon(
      ["M12 12a4 4 0 1 0 0-8 4 4 0 0 0 0 8z", "M4 20c0-4 3.6-6 8-6s8 2 8 6"],
      24,
      active
    ),
  more: () =>
    svgIcon(
      ["M12 12m-9 0a9 9 0 1 0 18 0a9 9 0 1 0 -18 0", "M8 12h.01", "M12 12h.01", "M16 12h.01"],
      24,
      false
    ),
  reply: () =>
    svgIcon(["M21 11.5a8.38 8.38 0 0 1-.9 3.8 8.5 8.5 0 0 1-7.6 4.7 8.38 8.38 0 0 1-3.8-.9L3 21l1.9-5.7a8.38 8.38 0 0 1-.9-3.8 8.5 8.5 0 0 1 4.7-7.6 8.38 8.38 0 0 1 3.8-.9h.5a8.48 8.48 0 0 1 8 8v.5z"], 18, false),
  repost: () =>
    svgIcon(["M17 1l4 4-4 4", "M3 11V9a4 4 0 0 1 4-4h14", "M7 23l-4-4 4-4", "M21 13v2a4 4 0 0 1-4 4H3"], 18, false),
  like: (active = false) =>
    svgIcon(
      ["M20.84 4.61a5.5 5.5 0 0 0-7.78 0L12 5.67l-1.06-1.06a5.5 5.5 0 0 0-7.78 7.78l1.06 1.06L12 21.23l7.78-7.78 1.06-1.06a5.5 5.5 0 0 0 0-7.78z"],
      18,
      active
    ),
  views: () => svgIcon(["M4 20v-7", "M10 20V6", "M16 20v-10", "M21 20v-4"], 18, false),
  bookmarkSm: (active = false) =>
    svgIcon(["M6 3h12a1 1 0 0 1 1 1v17l-7-4-7 4V4a1 1 0 0 1 1-1z"], 18, active),
  share: () =>
    svgIcon(["M4 12v8a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2v-8", "M16 6l-4-4-4 4", "M12 2v13"], 18, false),
  verified: () => {
    const svg = svgIcon(
      ["M22.25 12c0-1.43-.88-2.67-2.19-3.34.46-1.39.2-2.9-.81-3.91s-2.52-1.27-3.91-.81c-.66-1.31-1.91-2.19-3.34-2.19s-2.67.88-3.33 2.19c-1.4-.46-2.91-.2-3.92.81s-1.26 2.52-.8 3.91c-1.31.67-2.2 1.91-2.2 3.34s.89 2.67 2.2 3.34c-.46 1.39-.21 2.9.8 3.91s2.52 1.26 3.91.81c.67 1.31 1.91 2.19 3.34 2.19s2.68-.88 3.34-2.19c1.39.45 2.9.2 3.91-.81s1.27-2.52.81-3.91c1.31-.67 2.19-1.91 2.19-3.34zm-11.71 4.2L6.8 12.46l1.41-1.42 2.26 2.26 4.8-5.23 1.47 1.36-6.2 6.77z"],
      17,
      true
    );
    svg.style.color = "#1d9bf0";
    svg.style.flexShrink = "0";
    return svg;
  },
  dots: () => svgIcon(["M5 12h.01", "M12 12h.01", "M19 12h.01"], 18, false),
  back: () => svgIcon(["M19 12H5", "M12 19l-7-7 7-7"], 20, false),
  image: () =>
    svgIcon(["M3 5h18v14H3z", "M8.5 10a1.5 1.5 0 1 0 0-3 1.5 1.5 0 0 0 0 3z", "M21 15l-5-5L5 21"], 20, false),
  send: () => svgIcon(["M22 2L11 13", "M22 2l-7 20-4-9-9-4 20-7z"], 19, false),
};
