// expect: exit 123
// [over.ics.rank]/4.4: of pointer conversions of C* ([conv.ptr]/3), C* to B* beats C* to A* when B is
// derived from A, and B* to A* beats B* to void* (/4.4, first bullet)
struct A { int a; };
struct B : A { int b; };
struct C : B { int c; };
int f(A*) { return 1; }
int f(B*) { return 2; }
int g(A*) { return 20; }
int g(void*) { return 30; }
int h(const A*) { return 100; }
int h(void*) { return 200; }
int main() {
  C c;
  B b;
  return f(&c) + g(&b) + h(&b) + 1;
}
