import 'dart:async';
import 'dart:convert';
import 'dart:io';

import 'package:http/http.dart' as http;

class DiscoveredServer {
  const DiscoveredServer({
    required this.url,
    required this.name,
    required this.usersCount,
    required this.tweetsCount,
    required this.latencyMs,
  });

  final String url;
  final String name;
  final int usersCount;
  final int tweetsCount;
  final int latencyMs;
}

class DiscoveryService {
  static const int defaultDiscoveryPort = 45808;
  static const String probePayload = 'XCLONE_DISCOVER_V1';
  static const String expectedService = 'xclone-zeal-exhibition';

  /// Parses either a direct `http(s)://...` URL or a QR deep link
  /// `xclone://connect?url=http%3A%2F%2F10.171.15.212%3A8080`.
  static String? parseQrOrUrl(String raw) {
    final String trimmed = raw.trim();
    if (trimmed.isEmpty) return null;
    final Uri? uri = Uri.tryParse(trimmed);
    if (uri == null) return null;

    if (uri.scheme == 'xclone' && uri.host == 'connect') {
      final String? target = uri.queryParameters['url'];
      if (target == null || target.trim().isEmpty) return null;
      return normalizeUrl(target);
    }
    if (uri.scheme == 'http' || uri.scheme == 'https') {
      return normalizeUrl(trimmed);
    }
    return null;
  }

  static String normalizeUrl(String raw) {
    String u = raw.trim();
    if (!u.startsWith('http://') && !u.startsWith('https://')) {
      u = 'http://$u';
    }
    while (u.endsWith('/')) {
      u = u.substring(0, u.length - 1);
    }
    return u;
  }

  /// Verifies a server URL via `GET /health` without sending any auth tokens.
  static Future<DiscoveredServer?> verifyServer(
    String rawUrl, {
    http.Client? httpClient,
    Duration timeout = const Duration(seconds: 3),
  }) async {
    final String url = normalizeUrl(rawUrl);
    final http.Client client = httpClient ?? http.Client();
    final Stopwatch sw = Stopwatch()..start();
    try {
      final http.Response res = await client
          .get(Uri.parse('$url/health'))
          .timeout(timeout);
      sw.stop();
      if (res.statusCode != 200) return null;
      final dynamic decoded = jsonDecode(res.body);
      if (decoded is! Map<String, dynamic>) return null;
      if (decoded['status'] != 'ok') return null;
      return DiscoveredServer(
        url: url,
        name:
            decoded['project'] as String? ?? 'Zeal College X-Clone Exhibition',
        usersCount: (decoded['users'] as num?)?.toInt() ?? 0,
        tweetsCount: (decoded['tweets'] as num?)?.toInt() ?? 0,
        latencyMs: sw.elapsedMilliseconds,
      );
    } catch (_) {
      return null;
    } finally {
      if (httpClient == null) client.close();
    }
  }

  /// Discovers compatible C++ exhibition backends on the local Wi-Fi/hotspot
  /// via UDP port 45808, then verifies each candidate via `/health`.
  static Future<List<DiscoveredServer>> discoverLocalServers({
    int discoveryPort = defaultDiscoveryPort,
    Duration listenWindow = const Duration(milliseconds: 1600),
  }) async {
    final Set<String> candidateUrls = <String>{};
    RawDatagramSocket? socket;
    try {
      socket = await RawDatagramSocket.bind(InternetAddress.anyIPv4, 0);
      socket.broadcastEnabled = true;

      final List<InternetAddress> targets = <InternetAddress>[
        InternetAddress('255.255.255.255'),
      ];
      try {
        final List<NetworkInterface> ifaces = await NetworkInterface.list(
          type: InternetAddressType.IPv4,
        );
        for (final NetworkInterface iface in ifaces) {
          for (final InternetAddress addr in iface.addresses) {
            final List<String> parts = addr.address.split('.');
            if (parts.length == 4 && !addr.isLoopback) {
              targets.add(
                InternetAddress('${parts[0]}.${parts[1]}.${parts[2]}.255'),
              );
            }
          }
        }
      } catch (_) {}

      final StreamSubscription<RawSocketEvent> sub = socket.listen((
        RawSocketEvent event,
      ) {
        if (event != RawSocketEvent.read) return;
        final Datagram? dg = socket?.receive();
        if (dg == null) return;
        try {
          final dynamic decoded = jsonDecode(utf8.decode(dg.data));
          if (decoded is! Map<String, dynamic>) return;
          if (decoded['service'] != expectedService) return;
          final int port = (decoded['port'] as num?)?.toInt() ?? 8080;
          final String host = dg.address.address;
          candidateUrls.add('http://$host:$port');
          final String? advertisedHost = decoded['host'] as String?;
          if (advertisedHost != null && advertisedHost.isNotEmpty) {
            candidateUrls.add('http://$advertisedHost:$port');
          }
        } catch (_) {}
      });

      final List<int> bytes = utf8.encode(probePayload);
      for (final InternetAddress target in targets) {
        try {
          socket.send(bytes, target, discoveryPort);
        } catch (_) {}
      }

      await Future<void>.delayed(listenWindow);
      await sub.cancel();
    } catch (_) {
      // UDP discovery may be blocked on some networks; fall back gracefully.
    } finally {
      socket?.close();
    }

    final List<DiscoveredServer> verified = <DiscoveredServer>[];
    for (final String url in candidateUrls) {
      final DiscoveredServer? info = await verifyServer(url);
      if (info != null) {
        verified.add(info);
      }
    }
    return verified;
  }
}
