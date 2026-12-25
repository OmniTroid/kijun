// expect: ill-formed
// [class.copy.assign]/4: a user-declared copy assignment operator suppresses the move assignment operator, so the rvalue selects the deleted copy assignment operator
struct S { int v; S& operator=(const S&) = delete; }; int main() { S a{1}; a = S{2}; return a.v; }
