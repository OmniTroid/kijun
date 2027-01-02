// expect: ill-formed
// [class.copy.assign]/2 (S91): a class that declares a move assignment operator has its implicitly declared copy assignment
// operator defined as deleted
struct S { int v = 1; S& operator=(S&& o) { v = o.v; return *this; } };
int main() { S a, b; a = b; return a.v - 1; }
