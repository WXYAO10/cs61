#include <cstdio>
#include <iostream>
#include <cctype>

struct Counts {
    int lines;
    int words;
    int bytes;
};

Counts count_everything() {
    int l = 0;
    int w = 0;
    int b = 0;
    int c;
    bool in_word = false;

    while ((c = fgetc(stdin)) != EOF) {
        ++b;

        bool is_space = std::isspace(static_cast<unsigned char>(c));
        if (is_space) {
            in_word = false;
        }
        else if (!in_word) {
            ++w;
            in_word = true;
        }
        if (c == '\n') {
            ++l;
        }
    }
    return {l, w, b};
}


int main() {
    Counts ct = count_everything();
    std::cout << "lines " << ct.lines << " words " << ct.words << " bytes " << ct.bytes << "\n";
};