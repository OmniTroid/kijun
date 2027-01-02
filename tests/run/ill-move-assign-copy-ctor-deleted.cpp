// expect: ill-formed
// [class.copy.ctor]/6 (S91): a user-declared move assignment operator defines the implicitly declared copy constructor as
// deleted too
struct S { int v = 1; S() {} S& operator=(S&& o) { v = o.v; return *this; } };
int main() { S a; S b = a; return b.v; }
