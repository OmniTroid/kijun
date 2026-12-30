// expect: terminate
// [expr.delete]/5, [except.spec]/8, [except.handle]/7 (S64): an element's destructor has a non-throwing exception
// specification, so an exception leaving it during an array delete expression calls std::terminate
struct S { int i; S() : i(n++) {} ~S() { if (i == 1) throw 7; } static int n; };
int S::n = 0;
int main() { try { S* p = new S[3]; delete[] p; } catch (int) { return 3; } return 0; }
