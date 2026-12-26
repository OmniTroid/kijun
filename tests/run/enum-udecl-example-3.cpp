// expect: exit 0
// [enum.udecl]/3, example: in class scope the enumerators are available via member lookup: `s.orange`,
// `S::orange`, and `p->apple` ([expr.ref], [class.qual]/1)
enum class fruit { orange, apple };
struct S {
  using enum fruit;             // OK, introduces orange and apple into S
};
int main() {
  S s;
  S* p = &s;
  return (int)s.orange + (int)S::orange + (int)p->apple == 1 ? 0 : 1;
}
