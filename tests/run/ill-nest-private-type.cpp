// expect: ill-formed
// [class.access.general]/4 (example): a private nested class named outside
class A { class B { }; public: typedef B BB; }; int main() { A::B y; (void)y; return 0; }
