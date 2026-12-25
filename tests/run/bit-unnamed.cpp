// expect: exit 63
// [class.bit]/2: unnamed bit-fields are not members; one of width zero moves the next bit-field to
// the next allocation unit; [class.bit]/1 (implementation-defined layout, MODEL.md section 14)
struct A { char a : 3; int : 0; char b; };
struct B { char a; int : 4; char b; };
struct C { int x : 4; int : 8; int y : 4; };
struct D { char c; int b : 8; };
struct E { int a : 3; int b : 30; };
struct F { char c[3]; int b : 16; };
int main() {
  int r = 0;
  A a = {1, 2};                    // the unnamed bit-field takes no initializer-clause
  B b{.a = 3, .b = 4};
  if (a.a == 1 && a.b == 2 && b.a == 3 && b.b == 4) r += 1;
  C c = {5, 6};
  if (c.x == 5 && c.y == 6) r += 2;
  if (sizeof(A) == 5 && sizeof(B) == 3 && sizeof(C) == 4) r += 4;
  if (sizeof(D) == 4 && alignof(D) == 4) r += 8;
  if (sizeof(E) == 8 && sizeof(F) == 8) r += 16;
  C d = c;
  if (d.x == 5 && d.y == 6) r += 32;
  return r;
}
