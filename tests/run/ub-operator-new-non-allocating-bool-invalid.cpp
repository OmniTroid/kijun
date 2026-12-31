// expect: undefined
// [conv.lval]/3.3, [intro.object]/13, /16 (S80; CWG2899's example): a bool created over a byte holding 2, which is no value
// representation of bool (DESIGN.md component 1: only 0 and 1 are), then read
#include <new>
int main() { unsigned char c = 2; bool* b = static_cast<bool*>(operator new(sizeof(bool), &c)); return *b ? 3 : 4; }
