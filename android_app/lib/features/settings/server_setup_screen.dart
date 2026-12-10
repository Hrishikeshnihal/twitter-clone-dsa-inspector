import 'package:flutter/material.dart';

import '../../core/theme/x_colors.dart';
import '../../providers/app_state.dart';
import '../../services/discovery_service.dart';
import '../../shared/widgets/x_divider.dart';

class ServerSetupScreen extends StatefulWidget {
  const ServerSetupScreen({super.key});

  @override
  State<ServerSetupScreen> createState() => _ServerSetupScreenState();
}

class _ServerSetupScreenState extends State<ServerSetupScreen> {
  late final TextEditingController _urlController;
  final TextEditingController _qrController = TextEditingController();

  bool _discovering = false;
  bool _testing = false;
  String? _statusMessage;
  bool _statusSuccess = false;
  List<DiscoveredServer> _discovered = <DiscoveredServer>[];

  @override
  void initState() {
    super.initState();
    _urlController = TextEditingController();
    WidgetsBinding.instance.addPostFrameCallback((_) {
      final AppState state = AppStateScope.of(context);
      _urlController.text = state.serverBaseUrl;
      _testUrl(state.serverBaseUrl, saveOnSuccess: false);
    });
  }

  @override
  void dispose() {
    _urlController.dispose();
    _qrController.dispose();
    super.dispose();
  }

  Future<void> _discoverServers() async {
    setState(() {
      _discovering = true;
      _statusMessage = 'Scanning local Wi-Fi for Zeal Exhibition server...';
      _statusSuccess = false;
    });
    final List<DiscoveredServer> found =
        await DiscoveryService.discoverLocalServers();
    if (!mounted) return;
    setState(() {
      _discovering = false;
      _discovered = found;
      if (found.isEmpty) {
        _statusMessage =
            'No server found automatically. Make sure your phone and laptop are on the same Wi-Fi, or paste the QR/server address below.';
        _statusSuccess = false;
      } else {
        _statusMessage =
            'Found ${found.length} compatible server(s). Tap one to connect.';
        _statusSuccess = true;
      }
    });
  }

  Future<void> _testUrl(String rawUrl, {required bool saveOnSuccess}) async {
    final String? parsed = DiscoveryService.parseQrOrUrl(rawUrl);
    if (parsed == null) {
      setState(() {
        _statusMessage = 'Enter a valid URL (e.g. http://10.171.15.212:8080).';
        _statusSuccess = false;
      });
      return;
    }

    setState(() {
      _testing = true;
      _statusMessage = 'Testing $parsed/health...';
      _statusSuccess = false;
    });

    final DiscoveredServer? info = await DiscoveryService.verifyServer(parsed);
    if (!mounted) return;

    if (info == null) {
      setState(() {
        _testing = false;
        _statusMessage =
            'Cannot connect to the exhibition server at $parsed. Make sure your phone and laptop are connected to the same Wi-Fi.';
        _statusSuccess = false;
      });
      return;
    }

    if (saveOnSuccess) {
      await AppStateScope.of(context).updateServerUrl(info.url);
      if (!mounted) return;
    }

    setState(() {
      _testing = false;
      _urlController.text = info.url;
      _statusMessage =
          'Connected: ${info.url} (${info.usersCount} users, ${info.tweetsCount} posts, ${info.latencyMs}ms)';
      _statusSuccess = true;
    });

    if (saveOnSuccess) {
      ScaffoldMessenger.of(
        context,
      ).showSnackBar(SnackBar(content: Text('Connected to ${info.url}')));
    }
  }

  Future<void> _applyQrLink() async {
    final String? parsed = DiscoveryService.parseQrOrUrl(_qrController.text);
    if (parsed == null) {
      setState(() {
        _statusMessage =
            'Invalid QR link. Expected xclone://connect?url=... or http://<LAPTOP_IP>:8080.';
        _statusSuccess = false;
      });
      return;
    }
    _urlController.text = parsed;
    await _testUrl(parsed, saveOnSuccess: true);
  }

  @override
  Widget build(BuildContext context) {
    final AppState state = AppStateScope.of(context);
    final bool isDark = Theme.of(context).brightness == Brightness.dark;
    final Color secondaryText = isDark
        ? XColors.darkTextSecondary
        : XColors.lightTextSecondary;

    return Scaffold(
      appBar: AppBar(
        title: const Text(
          'Exhibition Server Setup',
          style: TextStyle(fontWeight: FontWeight.w700, fontSize: 18),
        ),
        bottom: const PreferredSize(
          preferredSize: Size.fromHeight(1),
          child: XDivider(),
        ),
      ),
      body: ListView(
        padding: const EdgeInsets.all(16),
        children: <Widget>[
          Container(
            padding: const EdgeInsets.all(14),
            decoration: BoxDecoration(
              borderRadius: BorderRadius.circular(12),
              border: Border.all(
                color: _statusSuccess
                    ? const Color(0xFF00BA7C)
                    : (isDark ? XColors.darkBorder : XColors.lightDivider),
              ),
            ),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: <Widget>[
                Row(
                  children: <Widget>[
                    Icon(
                      _statusSuccess ? Icons.wifi : Icons.wifi_off,
                      color: _statusSuccess
                          ? const Color(0xFF00BA7C)
                          : XColors.dangerRed,
                      size: 20,
                    ),
                    const SizedBox(width: 8),
                    Expanded(
                      child: Text(
                        'Active URL: ${state.serverBaseUrl}',
                        style: const TextStyle(fontWeight: FontWeight.w700),
                      ),
                    ),
                  ],
                ),
                if (_statusMessage != null) ...<Widget>[
                  const SizedBox(height: 8),
                  Text(
                    _statusMessage!,
                    style: TextStyle(
                      fontSize: 13,
                      color: _statusSuccess
                          ? const Color(0xFF00BA7C)
                          : secondaryText,
                    ),
                  ),
                ],
                const SizedBox(height: 10),
                Row(
                  children: <Widget>[
                    OutlinedButton.icon(
                      onPressed: _testing
                          ? null
                          : () => _testUrl(
                              _urlController.text,
                              saveOnSuccess: false,
                            ),
                      icon: const Icon(Icons.refresh, size: 18),
                      label: const Text('Retry / Test'),
                    ),
                    const SizedBox(width: 10),
                    FilledButton.icon(
                      onPressed: _discovering ? null : _discoverServers,
                      icon: _discovering
                          ? const SizedBox(
                              width: 14,
                              height: 14,
                              child: CircularProgressIndicator(strokeWidth: 2),
                            )
                          : const Icon(Icons.radar, size: 18),
                      label: const Text('Discover on Wi-Fi'),
                    ),
                  ],
                ),
              ],
            ),
          ),
          if (_discovered.isNotEmpty) ...<Widget>[
            const SizedBox(height: 16),
            const Text(
              'Discovered Exhibition Servers',
              style: TextStyle(fontWeight: FontWeight.w800, fontSize: 15),
            ),
            const SizedBox(height: 8),
            ..._discovered.map(
              (DiscoveredServer s) => Card(
                child: ListTile(
                  leading: const Icon(Icons.dns_outlined, color: XColors.xBlue),
                  title: Text(
                    s.url,
                    style: const TextStyle(fontWeight: FontWeight.w700),
                  ),
                  subtitle: Text(
                    '${s.name} · ${s.usersCount} users · ${s.latencyMs}ms',
                  ),
                  trailing: FilledButton(
                    onPressed: _testing
                        ? null
                        : () => _testUrl(s.url, saveOnSuccess: true),
                    child: const Text('Connect'),
                  ),
                ),
              ),
            ),
          ],
          const SizedBox(height: 20),
          const Text(
            'Manual Server Address',
            style: TextStyle(fontWeight: FontWeight.w800, fontSize: 15),
          ),
          const SizedBox(height: 8),
          TextField(
            controller: _urlController,
            keyboardType: TextInputType.url,
            decoration: const InputDecoration(
              labelText: 'Server URL',
              hintText: 'http://10.171.15.212:8080',
            ),
          ),
          const SizedBox(height: 10),
          FilledButton(
            onPressed: _testing
                ? null
                : () => _testUrl(_urlController.text, saveOnSuccess: true),
            child: Text(_testing ? 'Connecting...' : 'Test & Save Server'),
          ),
          const SizedBox(height: 24),
          const Text(
            'Connect via QR Link',
            style: TextStyle(fontWeight: FontWeight.w800, fontSize: 15),
          ),
          const SizedBox(height: 6),
          Text(
            'Scan the QR code on /exhibition.html using your phone camera, or paste the xclone://connect?url=... link below.',
            style: TextStyle(fontSize: 13, color: secondaryText),
          ),
          const SizedBox(height: 8),
          TextField(
            controller: _qrController,
            decoration: const InputDecoration(
              labelText: 'QR Connection Link',
              hintText:
                  'xclone://connect?url=http%3A%2F%2F10.171.15.212%3A8080',
            ),
          ),
          const SizedBox(height: 10),
          OutlinedButton.icon(
            onPressed: _testing ? null : _applyQrLink,
            icon: const Icon(Icons.qr_code_2),
            label: const Text('Connect via QR Link'),
          ),
        ],
      ),
    );
  }
}
