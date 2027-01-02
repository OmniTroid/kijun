// expect: exit 5
// [dcl.fct]/12 (S93): a const over a function type through a typedef-name is ignored, `const F*` a pointer to `F`; `F&&`
// an rvalue reference to function
typedef int F(int);
int g(int x) { return x; }
const F* q = g;
F&& rr = g;
int main() { return q(4) + rr(1); }
