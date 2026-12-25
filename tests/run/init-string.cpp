// expect: exit 31
// [dcl.init.string]: character arrays initialized by string literals
char gs[] = "hi";
int main() {
  int r = 0;
  char s[] = "abc";
  if (sizeof s == 4 && s[0] == 'a' && s[3] == 0) r += 1;
  char t[6] = {"xy"};
  if (t[1] == 'y' && t[2] == 0 && t[5] == 0) r += 2;
  unsigned char u[2] = "\xff";
  signed char sc[] = "\xff";
  if (u[0] == 255 && sc[0] == -1) r += 4;
  char rows[2][4] = {"ab", "cde"};
  if (rows[0][1] == 'b' && rows[0][3] == 0 && rows[1][2] == 'e') r += 8;
  char16_t w[] = u"z";
  if (sizeof w == 4 && w[0] == u'z' && gs[1] == 'i' && sizeof gs == 3) r += 16;
  return r;
}
