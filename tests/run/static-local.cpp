// expect: exit 2
// [stmt.dcl]/3: a block variable with static storage duration ([dcl.stc]/4, [basic.stc.static]/1),
// constant-initialized ([basic.start.static]/2), keeps its value between calls
int f() { static int n = 0; return ++n; }
int main() { f(); return f(); }
