// expect: exit 3
// [expr.static.cast]/12, [intro.object]/1, [class.union.general]/2, [basic.lval]/11 (S84, a bug since static_cast from void* entered
// the subset; MODEL.md 14's S84 [I], docs/UNCLEAR.md's [expr.static.cast]/12 entry): v points to u, whose active member is i; the
// conversion to char* gives a pointer to "an object b of type similar to T that is pointer-interconvertible with a", and the member
// c, never active, is no such object, so p points to u and *p reads byte 0 of u's object representation (3, the policy's byte order)
// through char; before S84 both tools took c for the object and called the read undefined ([basic.life]/8)
union U { char c; int i; };
int main() {
  U u;
  u.i = 0x0103;
  void* v = &u;
  char* p = static_cast<char*>(v);
  return *p;
}
