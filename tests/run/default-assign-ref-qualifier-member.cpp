// expect: exit 0
// [class.copy.assign]/12: T's implicit copy assignment operator assigns its member s, an lvalue, by S's `&`-qualified defaulted
// operator (S89)
struct S { int v; S& operator=(const S&) & = default; };
struct T { S s; int w; };
int main() { T a{{1}, 2}, b{{3}, 4}; a = b; return a.s.v + a.w == 7 ? 0 : 1; }
