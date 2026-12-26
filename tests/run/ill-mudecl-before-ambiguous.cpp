// expect: ill-formed
// [class.member.lookup]/5, /6: the search for N in D before the using-declarator finds an invalid
// declaration set, B1 and B2 declaring it differently; the using-declarator after it does not help
struct B1 { enum { N = 1 }; };
struct B2 { enum { N = 2 }; };
struct D : B1, B2 {
  enum { a = N + 1 };
  using B1::N;
};
int main() { return 0; }
