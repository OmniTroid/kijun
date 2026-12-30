// expect: not in the reference yet
// [conv.array], [intro.object]/13 (S71): an array-to-pointer conversion of a glvalue of type int[2] designating the start of storage
// operator new returned, holding no object: its array type, which the conversion does not carry, would choose the objects
int main() { int (*pa)[2] = static_cast<int (*)[2]>(operator new(2 * sizeof(int))); int* e = *pa; e[1] = 2; int r = e[1]; operator delete(pa); return r - 2; }
