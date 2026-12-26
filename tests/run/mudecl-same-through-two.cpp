// expect: exit 0
// [class.member.lookup]/5: B1 and B2 each name A::s by a using-declarator; the declaration sets of their
// lookup sets, the using-declarators replaced, are both {A::s}, so the merge in D is that set
struct A { static int s; enum { e = 4 }; };
int A::s = 3;
struct B1 : A { using A::s; using A::e; };
struct B2 : A { using A::s; using A::e; };
struct D : B1, B2 { };
int main() {
  if (D::s != 3) return 1;
  D d;
  d.s = 5;
  return A::s == 5 && D::e == 4 ? 0 : 2;
}
