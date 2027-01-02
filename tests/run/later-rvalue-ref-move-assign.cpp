// expect: not in the reference yet
// [class.copy.assign]/3 (S90): a user-declared move assignment operator
struct S { int v = 1; S& operator=(S&& o) { v = o.v; return *this; } }; int main() { S a, b; a = static_cast<S&&>(b); return a.v - 1; }
