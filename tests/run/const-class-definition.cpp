// expect: exit 0
// [dcl.type.general]/2, [dcl.spec.general]/1: a simple-declaration whose decl-specifier-seq is `const` and a
// class-specifier or an enum-specifier, before or after it, with init-declarators: the class or
// enumeration is defined, the variables are const; at namespace and block scope, `static` before it, and a
// member-declaration with member-declarators
const struct S { int a; } s{1};
const struct { int a; } s2 = {2};
struct T { int a; } const t{3};
const enum E { e0, e1, e2 } e = e2;
const union U { int a; float f; } u{4};
static const struct V { int a; } v{5};
struct X { const struct Y { int b; } y; int c; };
int main() {
  const struct L { int l; } l{6};
  static const struct M { int m; } m{7};
  const enum { b0, b1 } be = b1;
  S plain{8};
  plain.a = 1;
  X x{{2}, 3};
  x.c = 4;
  return s.a + s2.a + t.a + e + u.a + v.a + x.y.b + x.c + l.l + m.m + be + plain.a - 38;
}
