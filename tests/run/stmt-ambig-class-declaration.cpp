// expect: exit 2
// [stmt.ambig]/1: `S(y);` declares a variable `y` of class `S` in the inner block
struct S { int v; };
int main() { int y = 4; { S(y); y.v = 2; return y.v; } }
