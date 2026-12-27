// expect: exit 0
// [class.bit]/1: a bit-field's width an integral constant expression reading a bit-field of a constexpr object (S49;
// before, called ill-formed)
struct S { int a; unsigned b : 3; };
constexpr S s{1, 5};
struct Q { unsigned w : s.b; };
int main() { Q q{31}; q.w = 33; return q.w == 1 ? 0 : 1; }
