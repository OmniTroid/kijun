// expect: exit 0
// [expr.unary.op]/3, [class.mem.general]/3: `&S::b` for a member of an anonymous union member is a
// pointer to member of type `int S::*`, the member being a direct member of S; [expr.mptr.oper]/2,
// /3: `s.*p` and `ps->*p` designate that member of the union, to read the active member and to write
// it; [expr.eq]/5: pointers to members of one union compare equal, to a member outside it unequal,
// and a null member pointer value equal only to a null one
struct S {
  int x;
  union { int a; int b; char c; };
  int y;
  int get(int S::* p) const { return this->*p; }
};
int main() {
  S s{};
  S* ps = &s;
  int S::* pb = &S::b;
  int S::* pa = &S::a;
  int S::* px = &S::x;
  int S::* none = nullptr;
  s.b = 4;
  if (s.*pb != 4 || ps->*pb != 4 || s.get(pb) != 4) return 1;
  s.*pb = 6;
  ps->*pb += 1;
  if (s.b != 7) return 2;
  if (!(pa == pb) || pa != pb) return 3;
  if (pa == px || !(pb != px) || pb == &S::y) return 4;
  if (none == pa || pa == none || !(none == nullptr) || none != 0 || pa == nullptr) return 5;
  if (!pa || none) return 6;
  char S::* pc = &S::c;
  s.c = 'k';
  if (s.*pc != 'k') return 7;
  int S::* which = s.x ? px : pb;
  s.b = 9;
  if (s.*which != 9) return 8;
  const int S::* cb = pb;            // [conv.qual]
  if (s.*cb != 9 || cb != pa) return 9;
  return 0;
}
