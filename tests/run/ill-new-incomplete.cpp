// expect: ill-formed
// [expr.new]/1 (S63): the allocated type shall be a complete object type
struct S;
int main() { new S; return 0; }
