// expect: exit 0
// [intro.object]/13 (S68): an array of unsigned char implicitly created in storage operator new returned, by subscripts
int main() { unsigned char* c = static_cast<unsigned char*>(operator new(4)); c[0] = 1; c[3] = 2; int r = c[0] + c[3]; operator delete(c); return r - 3; }
