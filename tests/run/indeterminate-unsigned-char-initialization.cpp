// expect: exit 0
// [basic.indet]/2: an unsigned char object initialized from the indeterminate value of an unsigned char with dynamic storage
// duration is initialized to an indeterminate value, which is defined (S72; S71 stopped, earlier sessions called it undefined)
int main() { unsigned char* p = new unsigned char; unsigned char c = *p; (void)c; delete p; return 0; }
