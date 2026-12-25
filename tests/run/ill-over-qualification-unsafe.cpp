// expect: ill-formed
// [conv.qual]/3: int** does not convert to const int**, since const is added at the second level
// without const at the first
int main() { int* p = nullptr; int** pp = &p; const int** q = pp; return 0; }
