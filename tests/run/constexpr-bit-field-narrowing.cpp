// expect: exit 105
// [dcl.init.list]/7.4: a constant source whose value fits is not narrowing, a bit-field of a constexpr object
// included (S49; before, `d{s.i}` was called narrowing); a bit-field narrower than its type whose values the target
// holds is not narrowing, constant or not
struct S { unsigned b : 3; int i : 20; };
constexpr S s{5, 100};
S r{6, 7};
char c{s.b};
signed char d{s.i};
signed char e{r.b};
int main() { return c + d + (e == 6 ? 0 : 50); }
