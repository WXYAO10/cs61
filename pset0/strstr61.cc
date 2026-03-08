#include <cstring>
#include <cstdlib>
#include <cassert>
#include <cstdio>

char* mystrstr(const char* s1, const char* s2) {
    int k = 0;
    int first = 0;

    while (*(s1 + first) != 0) {
        while ((*(s2+k) != 0) && (*(s1 + first + k) == *(s2 + k))) {
            if (*(s2+k+1)==0) {
                return (char*)s1 + first;
            }
            k++;
        }
        ++first;
    }

    return nullptr;
}

int main(int argc, char* argv[]) {
    assert(argc == 3);
    printf("strstr(\"%s\", \"%s\") = %p\n",
           argv[1], argv[2], strstr(argv[1], argv[2]));
    printf("mystrstr(\"%s\", \"%s\") = %p\n",
           argv[1], argv[2], mystrstr(argv[1], argv[2]));
    assert(strstr(argv[1], argv[2]) == mystrstr(argv[1], argv[2]));
}