// expect: exit 0
// [class.copy.assign]/7 and its note, [over.match.funcs.general]/9 (S91): a defaulted move assignment operator defined as
// deleted (a member whose move assignment operator is deleted) is no candidate: the copy assignment operator assigns
extern "C" int putchar(int);
struct M { int v = 2; M& operator=(const M& o) { v = o.v; putchar(99); return *this; } M& operator=(M&&) = delete; };
struct S { M m; S& operator=(const S&) = default; S& operator=(S&&) = default; };
int main() { S a, b; a = static_cast<S&&>(b); putchar(10); return a.m.v - 2; }
