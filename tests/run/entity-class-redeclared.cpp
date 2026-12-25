// expect: exit 63
// [dcl.type.elab]/2, [class.pre]/1, /3, [basic.link]/8: `class-key identifier ;` and the
// class-specifier after it, and an elaborated-type-specifier between them, declare one class, at
// namespace scope and in a block scope
struct S;
struct S* p = nullptr;
struct S { int x; };
struct S;                         // a redeclaration, which has no effect
S s = {5};
int f(S* q) { return q->x; }
int main() {
  int r = 0;
  p = &s;
  if (f(p) == 5) r += 1;
  struct L;
  struct L* lp = nullptr;
  struct L { char c; int i; };
  L l = {'a', 7};
  lp = &l;
  if (lp->i == 7 && sizeof(L) == sizeof(struct L)) r += 2;
  struct L;
  struct L* again = &l;
  if (again == lp) r += 4;
  union U;
  union U { int a; char b; };
  U u;
  u.a = 9;
  union U* up = &u;
  if (up->a == 9) r += 8;
  class C;
  C* cp = nullptr;
  class C { public: int k; };
  C c = {3};
  cp = &c;
  if (cp->k == 3) r += 16;
  if (sizeof(struct S) == sizeof(int)) r += 32;
  return r;
}
