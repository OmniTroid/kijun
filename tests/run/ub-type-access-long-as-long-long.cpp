// expect: undefined
// [basic.lval]/11 (S70; before, the value 7 was read): long and long long are distinct signed integer types
// ([basic.fundamental]/1) of the same width on the target, but neither corresponds to the other (/2: the corresponding types are
// long and unsigned long, long long and unsigned long long), and they are not similar
int main() { long x = 7; return (int)*static_cast<long long*>(static_cast<void*>(&x)); }
