abstract final class Validators {
  static final RegExp _emailRegex = RegExp(r'^[^@\s]+@[^@\s]+\.[^@\s]+$');
  static final RegExp _handleRegex = RegExp(r'^[a-zA-Z0-9_]{3,15}$');

  static String? email(String? value) {
    final String v = (value ?? '').trim();
    if (v.isEmpty) return 'Email is required';
    if (!_emailRegex.hasMatch(v)) return 'Enter a valid email address';
    return null;
  }

  static String? password(String? value) {
    final String v = value ?? '';
    if (v.isEmpty) return 'Password is required';
    if (v.length < 8) return 'Password must be at least 8 characters';
    return null;
  }

  static String? displayName(String? value) {
    final String v = (value ?? '').trim();
    if (v.isEmpty) return 'Name is required';
    if (v.length > 50) return 'Name must be 50 characters or fewer';
    return null;
  }

  static String? handle(String? value) {
    final String v = (value ?? '').trim().replaceFirst(RegExp(r'^@'), '');
    if (v.isEmpty) return 'Username is required';
    if (!_handleRegex.hasMatch(v)) {
      return '3–15 letters, numbers, or underscores';
    }
    return null;
  }

  static String? tweetBody(String? value) {
    final String v = (value ?? '').trim();
    if (v.isEmpty) return 'Post cannot be empty';
    if (value!.length > 280) return 'Post exceeds 280 characters';
    return null;
  }
}
