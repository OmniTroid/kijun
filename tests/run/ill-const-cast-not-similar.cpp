// expect: ill-formed
// [expr.const.cast]/1, /3: const int* and long* are not similar
int main() { const int* cp = nullptr; long* p = const_cast<long*>(cp); (void)p; }
