// expect: exit 6
// [dcl.fct]/1, [dcl.init.ref]/5.1 (S93): a reference to a function returning `const int` binds the function
const int h(int x) { return x * 2; }
const int (&r)(int) = h;
int main() { return r(3); }
