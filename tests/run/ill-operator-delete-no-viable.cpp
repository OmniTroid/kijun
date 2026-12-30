// expect: ill-formed
// [over.match.viable]/4, [conv.ptr]/1 (S67): an int other than a null pointer constant does not convert to void*
int main() { operator delete(4); return 0; }
