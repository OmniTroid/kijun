// expect: exit 0
// [class.paths]/1: a declaration reached by several paths through the graph of base classes has
// the access of the path that gives most access: the static member and the member type of L are
// public members of D through B though private ones through A
struct L { static int s; typedef int T; enum { e = 3 }; };
int L::s = 4;
struct A : private L { };
struct B : public L { };
struct D : A, B { };
int main() {
  D::T t = D::s;
  int k = D::e;
  return t + k - 7;
}
