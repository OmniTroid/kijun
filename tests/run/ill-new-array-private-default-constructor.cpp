// expect: ill-formed
// [expr.new]/24, [class.access] (S64): the default constructor of the elements is private
class S { S() {} public: S(int) {} };
int main() { S* p = new S[2]; delete[] p; return 0; }
