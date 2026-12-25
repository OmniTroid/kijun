// expect: ill-formed
// [expr.const.init]/6: an element of a const array is not usable in a constant expression
int main() { const int k[2] = {4, 5}; switch (5) { case k[1]: return 1; } return 0; }
