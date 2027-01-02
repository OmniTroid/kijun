// expect: exit 0
// [class.copy.assign]/3 (S91, lifted from S90's stop): a user-declared move assignment operator assigns an xvalue
struct S { int v = 1; S& operator=(S&& o) { v = o.v; return *this; } }; int main() { S a, b; a = static_cast<S&&>(b); return a.v - 1; }
