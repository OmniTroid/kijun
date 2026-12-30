// expect: ill-formed
// [expr.new]/1 and its note (S63): references are not objects
int main() { new (int&); return 0; }
