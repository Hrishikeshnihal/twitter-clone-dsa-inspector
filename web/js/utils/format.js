const PALETTE = ["#1d9bf0", "#00ba7c", "#794bc4", "#ff7a00", "#f91880"];

export function colorForHandle(handle = "user") {
  let sum = 0;
  for (let i = 0; i < handle.length; i++) {
    sum += handle.charCodeAt(i);
  }
  return PALETTE[sum % PALETTE.length];
}

export function initialsForName(name = "X") {
  const parts = String(name).trim().split(/\s+/).filter(Boolean);
  if (parts.length === 0) return "X";
  return parts.slice(0, 2).map((p) => p[0].toUpperCase()).join("");
}

export function formatRelativeTime(ms) {
  if (!ms) return "";
  const diffSec = Math.floor((Date.now() - ms) / 1000);
  if (diffSec < 5) return "now";
  if (diffSec < 60) return `${diffSec}s`;
  const diffMin = Math.floor(diffSec / 60);
  if (diffMin < 60) return `${diffMin}m`;
  const diffHr = Math.floor(diffMin / 60);
  if (diffHr < 24) return `${diffHr}h`;
  const diffDay = Math.floor(diffHr / 24);
  if (diffDay < 7) return `${diffDay}d`;
  return new Date(ms).toLocaleDateString(undefined, { month: "short", day: "numeric" });
}

export function formatJoinedDate(ms) {
  if (!ms) return "Joined December 2026";
  return `Joined ${new Date(ms).toLocaleDateString(undefined, { month: "long", year: "numeric" })}`;
}

export function compactCount(n) {
  if (!n) return "";
  if (n < 1000) return String(n);
  if (n < 1000000) {
    const k = n / 1000;
    return k >= 10 ? `${Math.floor(k)}K` : `${k.toFixed(1)}K`;
  }
  return `${(n / 1000000).toFixed(1)}M`;
}
