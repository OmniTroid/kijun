// expect: ill-formed
// [conv.qual]: const cannot be dropped implicitly
int main() { const int c = 1; int* p = &c; return *p; }
