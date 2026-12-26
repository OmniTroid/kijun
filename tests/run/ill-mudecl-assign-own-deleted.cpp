// expect: ill-formed
// [class.copy.assign]/7, [over.ics.rank]/3.2.6, [dcl.fct.def.delete]/2: d = e selects D's implicit copy assignment
// operator, a better match than B's named by the using-declarator, and it is deleted (a const member)
struct B { int v = 0; };
struct D : B { using B::operator=; const int w = 1; };
int main() {
  D d, e;
  d = e;
  return 0;
}
