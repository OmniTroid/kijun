// expect: exit 0
// [intro.object]/13 (S68): the maximal array of long in storage operator new returned for 16 bytes, by its second element first
int main() { void* p = operator new(16); long* l = static_cast<long*>(p); l[1] = 5; l[0] = 4; int r = static_cast<int>(l[0] + l[1]); operator delete(p); return r - 9; }
