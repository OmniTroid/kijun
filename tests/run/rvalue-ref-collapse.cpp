// expect: exit 13
// [dcl.ref]/7 (S90): reference collapsing through typedef-names: `L&&` for `L` an lvalue reference is the lvalue reference,
// `R&` for `R` an rvalue reference an lvalue reference, `R&&` the rvalue reference; `using R = S&&;`
struct S { int v; };
typedef int& L;
typedef int&& RR;
using RS = S&&;
int main() {
  int i = 2;
  L&& a = i;
  a = 5;
  RR& b = i;
  RR&& q = 1;
  b += 1;
  RS r = S{6};
  return i + q + r.v;
}
