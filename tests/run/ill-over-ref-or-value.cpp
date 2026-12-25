// expect: ill-formed
// [over.ics.rank]/3.2.6 needs two reference bindings: binding const int& to an int lvalue and copying
// it into an int are both the identity, so the call is ambiguous (the example of /3.2.6)
int g(const int&) { return 1; }
int g(int) { return 2; }
int main() { int i = 0; return g(i); }
