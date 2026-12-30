// expect: undefined
// [expr.delete]/2 (S63): the operand points to an object with static storage duration
int g;
int main() { delete &g; return 0; }
