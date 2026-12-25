// expect: ill-formed
// [class.base.init]/9: the default member initializer is copy-initialization; a pointer does not convert to int
struct S { int a = nullptr; }; int main() { S s; return s.a; }
