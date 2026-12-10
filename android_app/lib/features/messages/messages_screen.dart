import 'package:flutter/material.dart';

import '../../core/networking/api_exception.dart';
import '../../core/theme/x_colors.dart';
import '../../core/utils/time_formatter.dart';
import '../../models/message_model.dart';
import '../../providers/app_state.dart';
import '../../shared/widgets/x_avatar.dart';
import '../../shared/widgets/x_divider.dart';
import 'chat_screen.dart';

class MessagesScreen extends StatefulWidget {
  const MessagesScreen({super.key, required this.onOpenDrawer});

  final VoidCallback onOpenDrawer;

  @override
  State<MessagesScreen> createState() => _MessagesScreenState();
}

class _MessagesScreenState extends State<MessagesScreen> {
  final TextEditingController _searchController = TextEditingController();

  @override
  void dispose() {
    _searchController.dispose();
    super.dispose();
  }

  Future<void> _openNewConversationDialog() async {
    final TextEditingController handleController = TextEditingController();
    final String? peerHandle = await showDialog<String>(
      context: context,
      builder: (BuildContext ctx) {
        return AlertDialog(
          backgroundColor: Theme.of(context).scaffoldBackgroundColor,
          title: const Text('New message'),
          content: TextField(
            controller: handleController,
            decoration: const InputDecoration(
              labelText: 'Username',
              prefixText: '@',
              hintText: 'alan_turing',
            ),
          ),
          actions: <Widget>[
            TextButton(
              onPressed: () => Navigator.of(ctx).pop(),
              child: const Text('Cancel'),
            ),
            FilledButton(
              onPressed: () =>
                  Navigator.of(ctx).pop(handleController.text.trim()),
              child: const Text('Start chat'),
            ),
          ],
        );
      },
    );
    handleController.dispose();

    if (peerHandle == null || peerHandle.isEmpty || !mounted) return;
    try {
      final ConversationModel conv = await AppStateScope.of(
        context,
      ).createOrOpenConversation(peerHandle);
      if (!mounted) return;
      Navigator.of(context).push(
        MaterialPageRoute<void>(
          builder: (_) => ChatScreen(conversationId: conv.id),
        ),
      );
    } on ApiException catch (e) {
      if (mounted) {
        ScaffoldMessenger.of(
          context,
        ).showSnackBar(SnackBar(content: Text(e.message)));
      }
    } catch (e) {
      if (mounted) {
        ScaffoldMessenger.of(
          context,
        ).showSnackBar(SnackBar(content: Text('Failed to open chat: $e')));
      }
    }
  }

  @override
  Widget build(BuildContext context) {
    final AppState state = AppStateScope.of(context);
    final bool isDark = Theme.of(context).brightness == Brightness.dark;
    final Color primaryText = isDark
        ? XColors.darkTextPrimary
        : XColors.lightTextPrimary;
    final Color secondaryText = isDark
        ? XColors.darkTextSecondary
        : XColors.lightTextSecondary;
    final Color pillColor = isDark ? XColors.darkSurface : XColors.lightSurface;

    final String q = _searchController.text.trim().toLowerCase();
    final List<ConversationModel> conversations = state.conversations
        .where((ConversationModel c) {
          if (q.isEmpty) return true;
          return c.peerName.toLowerCase().contains(q) ||
              c.peerHandle.toLowerCase().contains(q);
        })
        .toList(growable: false);

    return Scaffold(
      appBar: AppBar(
        leading: IconButton(
          onPressed: widget.onOpenDrawer,
          icon: XAvatar(
            name: state.currentUser?.displayName ?? 'User',
            color: state.currentUser?.avatarColor ?? XColors.xBlue,
            radius: 15,
          ),
        ),
        title: const Text(
          'Messages',
          style: TextStyle(fontWeight: FontWeight.w700, fontSize: 19),
        ),
        actions: <Widget>[
          IconButton(
            tooltip: 'New message',
            icon: const Icon(Icons.mail_outline_rounded),
            onPressed: _openNewConversationDialog,
          ),
        ],
        bottom: PreferredSize(
          preferredSize: const Size.fromHeight(54),
          child: Column(
            children: <Widget>[
              Padding(
                padding: const EdgeInsets.fromLTRB(16, 0, 16, 10),
                child: SizedBox(
                  height: 38,
                  child: TextField(
                    controller: _searchController,
                    onChanged: (_) => setState(() {}),
                    style: TextStyle(fontSize: 14, color: primaryText),
                    decoration: InputDecoration(
                      hintText: 'Search Direct Messages',
                      prefixIcon: Icon(
                        Icons.search,
                        size: 19,
                        color: secondaryText,
                      ),
                      filled: true,
                      fillColor: pillColor,
                      contentPadding: const EdgeInsets.symmetric(
                        horizontal: 14,
                      ),
                      border: OutlineInputBorder(
                        borderRadius: BorderRadius.circular(999),
                        borderSide: BorderSide.none,
                      ),
                      enabledBorder: OutlineInputBorder(
                        borderRadius: BorderRadius.circular(999),
                        borderSide: BorderSide.none,
                      ),
                      focusedBorder: OutlineInputBorder(
                        borderRadius: BorderRadius.circular(999),
                        borderSide: const BorderSide(
                          color: XColors.xBlue,
                          width: 1.2,
                        ),
                      ),
                    ),
                  ),
                ),
              ),
              const XDivider(),
            ],
          ),
        ),
      ),
      floatingActionButton: FloatingActionButton(
        onPressed: _openNewConversationDialog,
        tooltip: 'New message',
        child: const Icon(Icons.mark_chat_unread_outlined),
      ),
      body: RefreshIndicator(
        color: XColors.xBlue,
        onRefresh: state.loadConversations,
        child: conversations.isEmpty
            ? ListView(
                children: <Widget>[
                  const SizedBox(height: 80),
                  Center(
                    child: Text(
                      'No conversations yet. Tap the mail icon to start one.',
                      style: TextStyle(color: secondaryText),
                    ),
                  ),
                ],
              )
            : ListView.separated(
                itemCount: conversations.length,
                separatorBuilder: (_, _) => const XDivider(),
                itemBuilder: (BuildContext context, int index) {
                  final ConversationModel conv = conversations[index];
                  final ChatMessageModel? last = conv.lastMessage;
                  return ListTile(
                    contentPadding: const EdgeInsets.symmetric(
                      horizontal: 16,
                      vertical: 6,
                    ),
                    leading: XAvatar(
                      name: conv.peerName,
                      color: conv.peerColor,
                      radius: 22,
                    ),
                    title: Row(
                      children: <Widget>[
                        Flexible(
                          child: Text(
                            conv.peerName,
                            maxLines: 1,
                            overflow: TextOverflow.ellipsis,
                            style: TextStyle(
                              fontWeight: FontWeight.w700,
                              fontSize: 15,
                              color: primaryText,
                            ),
                          ),
                        ),
                        if (conv.peerVerified) ...<Widget>[
                          const SizedBox(width: 4),
                          const Icon(
                            Icons.verified,
                            size: 15,
                            color: XColors.verifiedBlue,
                          ),
                        ],
                        const SizedBox(width: 4),
                        Flexible(
                          child: Text(
                            '@${conv.peerHandle}',
                            maxLines: 1,
                            overflow: TextOverflow.ellipsis,
                            style: TextStyle(
                              fontSize: 13.5,
                              color: secondaryText,
                            ),
                          ),
                        ),
                      ],
                    ),
                    subtitle: last != null
                        ? Text(
                            last.text,
                            maxLines: 1,
                            overflow: TextOverflow.ellipsis,
                            style: TextStyle(
                              color: secondaryText,
                              fontSize: 14,
                            ),
                          )
                        : Text(
                            'Tap to open conversation',
                            style: TextStyle(
                              color: secondaryText,
                              fontSize: 13,
                            ),
                          ),
                    trailing: last != null
                        ? Text(
                            TimeFormatter.relativeShort(last.sentAt),
                            style: TextStyle(
                              fontSize: 12.5,
                              color: secondaryText,
                            ),
                          )
                        : null,
                    onTap: () {
                      Navigator.of(context).push(
                        MaterialPageRoute<void>(
                          builder: (_) => ChatScreen(conversationId: conv.id),
                        ),
                      );
                    },
                  );
                },
              ),
      ),
    );
  }
}
