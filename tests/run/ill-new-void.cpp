// expect: ill-formed
// [expr.new]/1 (S63): void is not a complete object type
int main() { new void; return 0; }
