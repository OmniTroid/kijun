// expect: undefined: pointer arithmetic outside the array [expr.add]/4
int main() { const char* p = "ab"; return *(p + 4); }
