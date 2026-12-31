// expect: exit 0
// [dcl.pre]/4, [dcl.meaning.general]/1, [class.mem.general]/18 (S77): the attribute-specifier-seq at the start of a
// simple-declaration or member-declaration appertains to each entity its declarators declare, one after a declarator-id to that
// entity; in a for statement's init-statement too, and in a declaration whose decl-specifier-seq defines a class
struct M { alignas(8) char a, b; char c alignas(4), d; };
static_assert(sizeof(M) == 16 && alignof(M) == 8);
alignas(16) struct P { char c; } p1, p2;
int main() {
  int n = 0;
  for (alignas(8) int i = 0; i < 3; ++i) n += i;
  alignas(8) static const int k = 2, l alignas(16) = 3;
  alignas(4) char x = 1, y alignas(8) = 2;
  return n + k + l + x + y - 11;
}
