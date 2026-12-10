import { closeModal, openModal } from "../components/modal.js";
import { showToast } from "../components/toast.js";
import { createAvatar, createTweetCard } from "../components/tweet-card.js";
import { UserService } from "../services/user-service.js";
import { State } from "../state.js";
import { clearEl, el } from "../utils/dom.js";
import { formatJoinedDate } from "../utils/format.js";
import { Icons } from "../utils/icons.js";

let profileTab = "posts";

export function renderProfilePage(handle, navigate) {
  const wrap = el("div");
  const content = el("div", {}, [
    el("div", { className: "loading-state", textContent: "Loading profile..." }),
  ]);
  wrap.appendChild(content);

  const openEditModal = (user, onSaved) => {
    const nameIn = el("input", { className: "form-input", value: user.display_name });
    const bioIn = el("input", { className: "form-input", value: user.bio || "" });
    const errEl = el("div", { className: "form-error", style: "display:none;" });
    const form = el(
      "form",
      {
        style: "padding:16px; display:flex; flex-direction:column; gap:12px;",
        onSubmit: async (e) => {
          e.preventDefault();
          try {
            const res = await UserService.updateMe(nameIn.value.trim(), bioIn.value.trim());
            if (res.user) State.setUser(res.user);
            closeModal();
            onSaved();
          } catch (err) {
            errEl.textContent = err.message || "Update failed.";
            errEl.style.display = "block";
          }
        },
      },
      [
        el("div", { className: "form-field" }, [el("label", { textContent: "Name" }), nameIn]),
        el("div", { className: "form-field" }, [el("label", { textContent: "Bio" }), bioIn]),
        errEl,
        el("button", { type: "submit", className: "btn-inverted", textContent: "Save" }),
      ]
    );
    openModal("Edit profile", form);
  };

  const openFollowModal = async (title, fetchFn) => {
    const res = await fetchFn(handle);
    const list = res.users || [];
    const box = el("div", { style: "max-height:400px; overflow-y:auto;" });
    if (list.length === 0) {
      box.appendChild(el("div", { className: "empty-state", textContent: "None yet." }));
    } else {
      for (const u of list) {
        box.appendChild(
          el(
            "div",
            {
              className: "suggest-row",
              style: "border-bottom:1px solid var(--border);",
              onClick: () => {
                closeModal();
                navigate(`#/profile/${u.handle}`);
              },
            },
            [
              el("div", { style: "display:flex; align-items:center; gap:10px;" }, [
                createAvatar(u.display_name, u.handle),
                el("div", {}, [
                  el("div", { className: "tweet-name", textContent: u.display_name }),
                  el("div", { className: "tweet-handle", textContent: `@${u.handle}` }),
                ]),
              ]),
            ]
          )
        );
      }
    }
    openModal(title, box);
  };

  const load = async () => {
    try {
      const [uRes, pRes] = await Promise.all([
        UserService.getProfile(handle),
        UserService.getUserPosts(handle),
      ]);
      const user = uRes.user;
      const posts = pRes.tweets || [];
      const isMe = State.user && State.user.id === user.id;

      clearEl(content);

      content.appendChild(
        el("header", { className: "sticky-header" }, [
          el("div", { className: "page-title-bar", style: "justify-content:flex-start; gap:18px;" }, [
            el(
              "button",
              { className: "icon-btn icon-btn-muted", "aria-label": "Back", onClick: () => window.history.back() },
              [Icons.back()]
            ),
            el("div", {}, [
              el("h1", { className: "page-title", textContent: user.display_name }),
              el("div", { className: "page-subtitle", textContent: `${posts.length} posts` }),
            ]),
          ]),
        ])
      );

      content.appendChild(el("div", { className: "profile-banner" }));
      content.appendChild(
        el("div", { className: "profile-info-wrap" }, [
          el("div", { className: "profile-avatar-row" }, [
            createAvatar(user.display_name, user.handle, "avatar-lg"),
            isMe
              ? el("button", {
                  className: "btn-outline",
                  textContent: "Edit profile",
                  onClick: () => openEditModal(user, load),
                })
              : el("div", { style: "display:flex; gap:8px; align-items:center;" }, [
                  el("button", {
                    className: "btn-outline",
                    textContent: "Message",
                    onClick: async () => {
                      try {
                        const { MessageService } = await import("../services/message-service.js");
                        await MessageService.createOrOpen(user.handle);
                        navigate("#/messages");
                      } catch (err) {
                        showToast(err.message || "Unable to start conversation");
                      }
                    },
                  }),
                  el("button", {
                    className: user.is_following ? "btn-outline" : "btn-inverted",
                    textContent: user.is_following ? "Following" : "Follow",
                    onClick: async () => {
                      try {
                        await UserService.toggleFollow(user.handle, user.is_following);
                        await Promise.all([load(), State.refreshFeeds(), State.refreshSidebarData()]);
                      } catch (err) {
                        showToast(err.message || "Follow failed");
                      }
                    },
                  }),
                ]),
          ]),
          el("div", { style: "display:flex; align-items:center; gap:6px;" }, [
            el("h2", { style: "font-size:21px; font-weight:800;", textContent: user.display_name }),
            user.verified ? Icons.verified() : null,
          ]),
          el("div", { className: "tweet-handle", textContent: `@${user.handle}` }),
          user.bio ? el("p", { style: "margin-top:10px; font-size:15px;", textContent: user.bio }) : null,
          el("div", { className: "tweet-handle", style: "margin-top:8px;", textContent: formatJoinedDate(user.created_at_ms) }),
          el("div", { className: "profile-stats" }, [
            el(
              "button",
              {
                className: "profile-stat-btn",
                onClick: () => openFollowModal("Following", UserService.getFollowing),
              },
              [el("strong", { textContent: String(user.following_count) }), " Following"]
            ),
            el(
              "button",
              {
                className: "profile-stat-btn",
                onClick: () => openFollowModal("Followers", UserService.getFollowers),
              },
              [el("strong", { textContent: String(user.followers_count) }), " Followers"]
            ),
          ]),
        ])
      );

      const tabsEl = el("div", { className: "tab-row-4", style: "border-bottom:1px solid var(--border);" });
      const listArea = el("div");

      const renderTabContent = () => {
        clearEl(tabsEl);
        for (const [k, label] of [
          ["posts", "Posts"],
          ["replies", "Replies"],
          ["media", "Media"],
          ["likes", "Likes"],
        ]) {
          tabsEl.appendChild(
            el("button", {
              className: `tab-btn ${profileTab === k ? "active" : ""}`,
              textContent: label,
              onClick: () => {
                profileTab = k;
                renderTabContent();
              },
            })
          );
        }

        clearEl(listArea);
        if (profileTab === "posts") {
          if (posts.length === 0) {
            listArea.appendChild(el("div", { className: "empty-state", textContent: "No posts yet." }));
          } else {
            for (const tw of posts) listArea.appendChild(createTweetCard(tw, navigate));
          }
        } else if (profileTab === "replies") {
          listArea.appendChild(
            el("div", {
              className: "empty-state",
              textContent: "User replies tab requires a dedicated backend endpoint (not yet implemented).",
            })
          );
        } else if (profileTab === "media") {
          listArea.appendChild(
            el("div", {
              className: "empty-state",
              textContent: "Media uploads are not yet supported by the backend.",
            })
          );
        } else {
          const liked = isMe ? State.forYouTweets.filter((t) => t.is_liked) : [];
          if (!isMe) {
            listArea.appendChild(el("div", { className: "empty-state", textContent: "Other users' likes are private." }));
          } else if (liked.length === 0) {
            listArea.appendChild(el("div", { className: "empty-state", textContent: "No liked posts in feed." }));
          } else {
            for (const tw of liked) listArea.appendChild(createTweetCard(tw, navigate));
          }
        }
      };

      content.appendChild(tabsEl);
      content.appendChild(listArea);
      renderTabContent();
    } catch (err) {
      clearEl(content);
      content.appendChild(
        el("div", { className: "error-state", textContent: err.message || "Failed to load profile." })
      );
    }
  };

  load();
  return wrap;
}
