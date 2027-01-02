// expect: exit 0
// [class.copy.ctor]/10, /15 (S91): a defaulted move constructor of a class with a reference member is not deleted; it binds
// the new reference to the object the old one refers to
struct S { int& r; S(int& x) : r(x) {} S(S&&) = default; };
int main() { int x = 2; S a(x); S b = static_cast<S&&>(a); b.r = 5; return x - 5; }
