// expect: exit 0
// [basic.lookup.argdep]/3: the associated entities of a pointer or an array are those of its element
// type, of a reference those of the type it refers to (an argument's type is not a reference,
// [expr.type]/1), and of a pointer to a data member of class X those of the member type and of X
namespace N {
  struct S { int m = 4; };
  int p(S*) { return 1; }
  int r(const S& s) { return s.m; }
  int a(S* q) { return q[1].m; }
}
namespace M {
  struct T { int x = 6; };
  int pm(int T::*) { return 5; }
}
namespace K { struct V { }; }
namespace L { int pv(K::V M::T::*) { return 8; } }
int main() {
  N::S s;
  N::S arr[2];
  arr[1].m = 3;
  N::S& ref = s;
  if (p(&s) != 1) return 1;
  if (r(ref) != 4) return 2;
  if (a(arr) != 3) return 3;
  if (pm(&M::T::x) != 5) return 4;
  return 0;
}
