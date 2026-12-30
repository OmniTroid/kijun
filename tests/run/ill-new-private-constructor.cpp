// expect: ill-formed
// [expr.new]/24, [class.access] (S63): the selected constructor is private
class S { S() {} };
int main() { new S; return 0; }
