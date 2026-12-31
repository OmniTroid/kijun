// expect: ill-formed
// [stmt.pre]/6: the decision variable contextually converted to bool; if that conversion is ill-formed, the program is
struct S { int v; };
int main() { if (S s = S{1}) return s.v; return 0; }
