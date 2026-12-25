// expect: ill-formed
// [class.bit]/2: an unnamed bit-field is not cv-qualified
struct S { const int : 3; int x; }; int main() { S s{1}; return s.x - 1; }
