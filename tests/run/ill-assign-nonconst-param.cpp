// expect: ill-formed
// [class.copy.assign]/1 (note and example): only `X& operator=(X&)` cannot assign a const X
struct X { int v; X& operator=(X&) { return *this; } }; int main() { const X cx{1}; X x{2}; x = cx; return x.v; }
