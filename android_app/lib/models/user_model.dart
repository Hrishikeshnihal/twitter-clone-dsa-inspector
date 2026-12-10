import 'package:flutter/material.dart';

class UserModel {
  const UserModel({
    required this.id,
    required this.displayName,
    required this.handle,
    required this.bio,
    required this.avatarColor,
    required this.bannerColor,
    this.email = '',
    this.verified = false,
    this.followersCount = 0,
    this.followingCount = 0,
    this.isFollowing = false,
    this.joinedLabel = 'Joined December 2026',
  });

  final String id;
  final String displayName;
  final String handle;
  final String bio;
  final String email;
  final Color avatarColor;
  final Color bannerColor;
  final bool verified;
  final int followersCount;
  final int followingCount;
  final bool isFollowing;
  final String joinedLabel;

  static const List<Color> _palette = <Color>[
    Color(0xFF1D9BF0),
    Color(0xFF00BA7C),
    Color(0xFF794BC4),
    Color(0xFFFF7A00),
    Color(0xFFF91880),
  ];

  static Color colorForHandle(String handle) {
    int sum = 0;
    for (final int code in handle.codeUnits) {
      sum += code;
    }
    return _palette[sum % _palette.length];
  }

  factory UserModel.fromJson(Map<String, dynamic> json) {
    final String h = json['handle'] as String? ?? 'user';
    final int createdMs = (json['created_at_ms'] as num?)?.toInt() ?? 0;
    String joined = 'Joined December 2026';
    if (createdMs > 0) {
      final DateTime dt = DateTime.fromMillisecondsSinceEpoch(createdMs);
      const List<String> months = <String>[
        'January',
        'February',
        'March',
        'April',
        'May',
        'June',
        'July',
        'August',
        'September',
        'October',
        'November',
        'December',
      ];
      joined = 'Joined ${months[dt.month - 1]} ${dt.year}';
    }
    return UserModel(
      id: (json['id'] ?? '').toString(),
      displayName: json['display_name'] as String? ?? h,
      handle: h,
      bio: json['bio'] as String? ?? '',
      email: json['email'] as String? ?? '',
      avatarColor: colorForHandle(h),
      bannerColor: const Color(0xFF15202B),
      verified: json['verified'] as bool? ?? false,
      followersCount: (json['followers_count'] as num?)?.toInt() ?? 0,
      followingCount: (json['following_count'] as num?)?.toInt() ?? 0,
      isFollowing: json['is_following'] as bool? ?? false,
      joinedLabel: joined,
    );
  }

  UserModel copyWith({
    String? displayName,
    String? handle,
    String? bio,
    int? followersCount,
    int? followingCount,
    bool? isFollowing,
  }) {
    return UserModel(
      id: id,
      displayName: displayName ?? this.displayName,
      handle: handle ?? this.handle,
      bio: bio ?? this.bio,
      email: email,
      avatarColor: avatarColor,
      bannerColor: bannerColor,
      verified: verified,
      followersCount: followersCount ?? this.followersCount,
      followingCount: followingCount ?? this.followingCount,
      isFollowing: isFollowing ?? this.isFollowing,
      joinedLabel: joinedLabel,
    );
  }
}
