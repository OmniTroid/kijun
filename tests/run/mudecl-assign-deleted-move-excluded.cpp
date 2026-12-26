// expect: exit 0
// [over.match.funcs.general]/9: B's defaulted move assignment operator is defined as deleted (no move or copy
// of its member from an xvalue, [class.copy.assign]/7) and so is no candidate, also named by D's
// using-declarator; d = B() takes D::operator=(const B&)
struct N { N& operator=(N&) { return *this; } };
struct B { N n; int v = 0; };
struct D : B { using B::operator=; D& operator=(const B& b) { v = b.v + 1; return *this; } };
B make() { B b; b.v = 2; return b; }
int main() {
  D d;
  d = make();
  return d.v == 3 ? 0 : 1;
}
