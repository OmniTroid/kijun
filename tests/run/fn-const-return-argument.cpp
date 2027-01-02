// expect: exit 10
// [dcl.fct]/1, [over.best.ics.general] (S93): a function returning `const int` and its address passed to a parameter of
// type `const int (*)(int)`
const int h(int x) { return x; }
int use(const int (*p)(int)) { return p(5); }
int main() { return use(h) + use(&h); }
