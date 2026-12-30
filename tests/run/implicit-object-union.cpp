// expect: exit 0
// [intro.object]/13, [class.union.general]/5 (S68): a union implicitly created in storage operator new returned: an assignment
// whose left operand is a member access nominating a member makes it active, under either reading of whether implicit object
// creation can create a union with an active member (docs/UNCLEAR.md), and a later one changes the active member
union U { int i; float f; };
int main() {
  U* u = static_cast<U*>(operator new(sizeof(U)));
  u->i = 3;
  int r = u->i;
  u->f = 1.5f;
  bool b = u->f == 1.5f;
  operator delete(u);
  return r - 3 + (b ? 0 : 1);
}
