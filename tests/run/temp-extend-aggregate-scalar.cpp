// expect: exit 0
// [class.temporary]/6, [dcl.init.ref]/5, [dcl.init.list]/3.9, /3.10: reference members of scalar type bound to
// temporaries, of the element's type and converted, from an expression and from a braced list (`{}` value-initializes
// the temporary; before S44 called ill-formed, a bug), persist with the variable (S44)
struct I { const int& i; };
struct L { const long& l; };
struct C { const char& c; };
int main() {
  I a{1};
  L b{2};
  I c{{3}};
  I d{{}};
  C e{'x'};
  return a.i + b.l + c.i + d.i + (e.c == 'x') - 7;
}
