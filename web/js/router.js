export function parseRoute(hash) {
  const clean = (hash || "#/home").split("?")[0];
  const queryPart = (hash || "").split("?")[1] || "";
  const params = new URLSearchParams(queryPart);

  if (clean.startsWith("#/profile/")) {
    return { name: "profile", param: decodeURIComponent(clean.slice("#/profile/".length)), params };
  }
  if (clean.startsWith("#/tweet/")) {
    return { name: "tweet", param: clean.slice("#/tweet/".length), params };
  }
  if (clean === "#/explore") return { name: "explore", param: params.get("q") || "", params };
  if (clean === "#/notifications") return { name: "notifications", param: "", params };
  if (clean === "#/messages") return { name: "messages", param: "", params };
  if (clean === "#/bookmarks") return { name: "bookmarks", param: "", params };
  if (clean === "#/settings") return { name: "settings", param: "", params };
  return { name: "home", param: "", params };
}
