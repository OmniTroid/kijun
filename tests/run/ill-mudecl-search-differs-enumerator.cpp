// expect: ill-formed (no diagnostic required)
// [class.member.lookup]/6: the search for D::N in D before the using-declarator finds B2::N through the base
// class B2; the search from a complete-class context finds B1::N, which the using-declarator names
struct B1 { enum { N = 1 }; };
struct B2 : B1 { enum { N = 2 }; };
struct D : B2 {
  enum { a = D::N + 0 };
  using B1::N;
};
int main() { return 0; }
