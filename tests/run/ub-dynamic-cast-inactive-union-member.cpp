// expect: undefined
// [expr.dynamic.cast]/7, [class.union.general]/2 (S75): `u.b` is not the active member, so not within its lifetime; a
// dynamic_cast to its own class of a pointer to it
struct S { int v; };
union U { S a; S b; };
int main() {
  U u{{1}};
  S* q = dynamic_cast<S*>(&u.b);
  return q ? 0 : 1;
}
