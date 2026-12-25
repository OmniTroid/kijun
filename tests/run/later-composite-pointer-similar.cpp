// expect: not in the reference yet
// [expr.type]/4.6: int** and const int** are similar, with the composite pointer type
// const int* const*
int main() { int* p = nullptr; int** a = &p; const int** b = nullptr; return a == b; }
