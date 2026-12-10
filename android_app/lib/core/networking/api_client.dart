import 'dart:async';
import 'dart:convert';
import 'dart:io';

import 'package:flutter/foundation.dart';
import 'package:http/http.dart' as http;

import '../constants/api_endpoints.dart';
import 'api_exception.dart';

/// Centralized REST API client for the C++ Crow backend.
class ApiClient {
  ApiClient({
    String? baseUrl,
    http.Client? httpClient,
    this.timeout = const Duration(seconds: 10),
    this.onUnauthorized,
  }) : _baseUrl = _normalizeBaseUrl(baseUrl ?? ApiEndpoints.defaultBaseUrl),
       _client = httpClient ?? http.Client();

  String _baseUrl;
  final http.Client _client;
  final Duration timeout;
  final VoidCallback? onUnauthorized;
  String? _bearerToken;

  String get baseUrl => _baseUrl;
  String? get bearerToken => _bearerToken;

  void setBaseUrl(String url) {
    _baseUrl = _normalizeBaseUrl(url);
  }

  void setToken(String? token) {
    _bearerToken = (token == null || token.isEmpty) ? null : token;
  }

  static String _normalizeBaseUrl(String raw) {
    final String trimmed = raw.trim();
    if (trimmed.endsWith('/')) {
      return trimmed.substring(0, trimmed.length - 1);
    }
    return trimmed;
  }

  Uri buildUri(String path, [Map<String, String>? queryParameters]) {
    final Uri base = Uri.parse('$_baseUrl$path');
    if (queryParameters == null || queryParameters.isEmpty) {
      return base;
    }
    return base.replace(queryParameters: queryParameters);
  }

  Map<String, String> _headers({bool jsonBody = false}) {
    final Map<String, String> headers = <String, String>{
      'Accept': 'application/json',
    };
    if (jsonBody) {
      headers['Content-Type'] = 'application/json';
    }
    if (_bearerToken != null) {
      headers['Authorization'] = 'Bearer $_bearerToken';
    }
    return headers;
  }

  Future<Map<String, dynamic>> get(
    String path, {
    Map<String, String>? queryParameters,
    int maxRetries = 1,
  }) async {
    final Uri uri = buildUri(path, queryParameters);
    int attempt = 0;
    while (true) {
      try {
        final http.Response res = await _client
            .get(uri, headers: _headers())
            .timeout(timeout);
        return _handleResponse(res);
      } on ApiException {
        rethrow;
      } on TimeoutException {
        if (attempt < maxRetries) {
          attempt++;
          continue;
        }
        throw const ApiException(
          message: 'Request timed out. Check your connection to the server.',
          isNetworkError: true,
        );
      } on SocketException {
        if (attempt < maxRetries) {
          attempt++;
          continue;
        }
        throw ApiException(
          message:
              'Cannot connect to the exhibition server at $_baseUrl. Make sure your phone and laptop are connected to the same Wi-Fi.',
          isNetworkError: true,
        );
      } on http.ClientException {
        throw ApiException(
          message: 'Network error while connecting to $_baseUrl.',
          isNetworkError: true,
        );
      }
    }
  }

  Future<Map<String, dynamic>> post(
    String path, {
    Map<String, dynamic>? body,
  }) async {
    return _sendWithBody(
      () => _client
          .post(
            buildUri(path),
            headers: _headers(jsonBody: true),
            body: body != null ? jsonEncode(body) : null,
          )
          .timeout(timeout),
    );
  }

  Future<Map<String, dynamic>> patch(
    String path, {
    Map<String, dynamic>? body,
  }) async {
    return _sendWithBody(
      () => _client
          .patch(
            buildUri(path),
            headers: _headers(jsonBody: true),
            body: body != null ? jsonEncode(body) : null,
          )
          .timeout(timeout),
    );
  }

  Future<Map<String, dynamic>> delete(String path) async {
    return _sendWithBody(
      () =>
          _client.delete(buildUri(path), headers: _headers()).timeout(timeout),
    );
  }

  Future<Map<String, dynamic>> _sendWithBody(
    Future<http.Response> Function() send,
  ) async {
    try {
      final http.Response res = await send();
      return _handleResponse(res);
    } on ApiException {
      rethrow;
    } on TimeoutException {
      throw const ApiException(
        message: 'Request timed out. Please try again.',
        isNetworkError: true,
      );
    } on SocketException {
      throw ApiException(
        message: 'Cannot reach server at $_baseUrl.',
        isNetworkError: true,
      );
    } on http.ClientException {
      throw ApiException(
        message: 'Network error while communicating with server.',
        isNetworkError: true,
      );
    }
  }

  Map<String, dynamic> _handleResponse(http.Response res) {
    Map<String, dynamic> decoded = <String, dynamic>{};
    if (res.body.isNotEmpty) {
      try {
        final dynamic parsed = jsonDecode(res.body);
        if (parsed is Map<String, dynamic>) {
          decoded = parsed;
        } else {
          throw const ApiException(
            message: 'Unexpected response format from server.',
          );
        }
      } on FormatException {
        throw ApiException(
          message: 'Invalid JSON response (HTTP ${res.statusCode}).',
          statusCode: res.statusCode,
        );
      }
    }

    if (res.statusCode >= 200 && res.statusCode < 300) {
      return decoded;
    }

    if (res.statusCode == 401) {
      onUnauthorized?.call();
    }

    final String msg =
        (decoded['error'] as String?) ??
        switch (res.statusCode) {
          400 => 'Invalid request.',
          401 => 'Session expired or invalid credentials.',
          403 => 'You do not have permission for this action.',
          404 => 'Requested resource was not found.',
          409 => 'Action conflicts with existing state.',
          429 => 'Too many requests. Please wait a moment.',
          _ => 'Server error (HTTP ${res.statusCode}).',
        };

    throw ApiException(message: msg, statusCode: res.statusCode);
  }

  void dispose() {
    _client.close();
  }
}
