#ifndef OX_TEST_CHECK_H
#define OX_TEST_CHECK_H

void check(bool condition, const char *expression, const char *file, int line);
int check_failures(void);

#define CHECK(expression) check((expression), #expression, __FILE__, __LINE__)

#endif
