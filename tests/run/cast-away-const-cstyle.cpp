// expect: exit 7
// [expr.cast]/4, [expr.type.conv]/2: casts in C-style and functional notation that are const_casts
// ([expr.const.cast]/3, /4): of a pointer, a scalar lvalue, a class lvalue, a pointer to data member, and in
// functional notation through a typedef-name; the reads are defined
struct S { int a; };
const int c = 1;
const S cs{2};
typedef int* P;
int main() {
  const int* cp = &c;
  int* p = (int*)cp;
  int& r = (int&)c;
  S& s = (S&)cs;
  const int S::* cpm = &S::a;
  int S::* pm = (int S::*)cpm;
  P q = P(cp);
  return *p + r + s.a + (cs.*pm) + *q;
}
