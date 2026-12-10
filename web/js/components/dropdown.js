import { el } from "../utils/dom.js";

let activeMenu = null;

export function closeDropdown() {
  if (activeMenu) {
    activeMenu.remove();
    activeMenu = null;
  }
}

export function openDropdown(anchorEl, items) {
  closeDropdown();
  const rect = anchorEl.getBoundingClientRect();
  const menu = el(
    "div",
    {
      className: "dropdown-menu",
      role: "menu",
    },
    items.map((item) =>
      el(
        "button",
        {
          className: `dropdown-item ${item.danger ? "danger" : ""}`,
          role: "menuitem",
          onClick: (e) => {
            e.stopPropagation();
            closeDropdown();
            item.onClick();
          },
        },
        [item.label]
      )
    )
  );

  document.body.appendChild(menu);
  const menuRect = menu.getBoundingClientRect();
  const fitsBelow = rect.bottom + 4 + menuRect.height <= window.innerHeight - 12;
  const top = fitsBelow
    ? rect.bottom + 4
    : Math.max(12, rect.top - menuRect.height - 4);
  const left = Math.max(12, Math.min(rect.left, window.innerWidth - menuRect.width - 12));
  menu.style.top = `${top}px`;
  menu.style.left = `${left}px`;
  activeMenu = menu;

  const dismiss = (e) => {
    if (!menu.contains(e.target)) {
      closeDropdown();
      document.removeEventListener("click", dismiss);
    }
  };
  setTimeout(() => document.addEventListener("click", dismiss), 0);
}
