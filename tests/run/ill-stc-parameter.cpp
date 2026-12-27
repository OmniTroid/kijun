// expect: ill-formed
// [dcl.stc]/4: no static function parameters
int f(static int x) { return x; }
int main() { return f(0); }
