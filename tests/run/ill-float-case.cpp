// expect: ill-formed
// [stmt.switch]/2: a converted constant expression admits no floating-integral conversion ([expr.const.const]/8)
int main() { switch (1) { case 1.0: return 1; } return 0; }
