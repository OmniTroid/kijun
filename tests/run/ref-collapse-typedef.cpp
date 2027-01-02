// expect: exit 14
// [dcl.ref]/7: a typedef-name denoting a reference type TR to T: an attempt to create "lvalue reference to cv TR" creates
// "lvalue reference to T" (reference collapsing), the cv-qualifiers ignored ([dcl.ref]/1): in variables, parameters,
// parenthesized declarators, typedef and alias declarations and members (before S90, "a reference to a reference")
typedef int& L;
typedef L& LL;
struct S { LL m; };
int f(L (&r)) { r = 7; return r; }
int main() {
  int i = 2; L& r1 = i; const L& r2 = i; r1 = 5; L (&r3) = i; r3 = r2 + 1;
  int j = f(i);
  j += i;
  S s{i}; s.m = 4; LL r = i; using A = L&; A q = r; q += 1;
  return j - 14 + i + 9;
}
