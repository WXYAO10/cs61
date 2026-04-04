#include "m61.hh"
#include <cstdlib>
#include <cstddef>
#include <cstring>
#include <cstdio>
#include <cinttypes>
#include <cassert>
#include <sys/mman.h>
#include <map>

unsigned long long ntotal = 0;
unsigned long long nfail = 0;
unsigned long long nactive = 0;
unsigned long long active_size = 0;
unsigned long long total_size = 0;
uintptr_t heap_min;
uintptr_t heap_max;

std::map<void*, size_t> active_sizes;
std::map<void*, size_t> freed_allocs;
std::map<void*, size_t> historical_frees;

struct Header {
    size_t req_sz;
};

const size_t guard_sz = 16;

struct m61_memory_buffer {
    char* buffer;
    size_t pos = 0;
    size_t size = 8 << 20; /* 8 MiB */

    m61_memory_buffer();
    ~m61_memory_buffer();
};

static m61_memory_buffer default_buffer;


m61_memory_buffer::m61_memory_buffer() {
    void* buf = mmap(nullptr,    // Place the buffer at a random address
        this->size,              // Buffer should be 8 MiB big
        PROT_WRITE,              // We want to read and write the buffer
        MAP_ANON | MAP_PRIVATE, -1, 0);
                                 // We want memory freshly allocated by the OS
    assert(buf != MAP_FAILED);
    this->buffer = (char*) buf;
}

m61_memory_buffer::~m61_memory_buffer() {
    munmap(this->buffer, this->size);
}

static void* m61_find_free_space(size_t sz) {
    // do we have a freed allocation that will work?
    for (std::map<void*, size_t>::iterator iter=freed_allocs.begin();
            iter != freed_allocs.end();
            iter++) {
                void* freed_ptr = iter -> first;
                if (freed_allocs[freed_ptr] >= sz) {
                    void* ptr = freed_ptr;
                    return ptr;
                }
            }
    // otherwise fail
    return nullptr;
}





/// m61_malloc(sz, file, line)
///    Returns a pointer to `sz` bytes of freshly-allocated dynamic memory.
///    The memory is not initialized. If `sz == 0`, then m61_malloc may
///    return either `nullptr` or a pointer to a unique allocation.
///    The allocation request was made at source code location `file`:`line`.

void* m61_malloc(size_t sz, const char* file, int line) {
    (void) file, (void) line;   // avoid uninitialized variable warnings
    // Your code here.
    size_t sz_orig = sz;
    
    size_t tot_sz = sz_orig + 2*guard_sz + sizeof(Header);

    unsigned long res = tot_sz % alignof(std::max_align_t);
    if (res != 0) {
        tot_sz += (alignof(std::max_align_t) - res);
        }

    void* freed_attempt = m61_find_free_space(tot_sz);
    void* ptr = nullptr;
    void* block_start = nullptr;

    if (freed_attempt != nullptr) {
        block_start = freed_attempt;
        unsigned char* p_start = static_cast<unsigned char*>(block_start);

        size_t tot_free = freed_allocs[freed_attempt];
        if (tot_free > tot_sz) {
            freed_allocs[p_start + tot_sz] = tot_free - tot_sz;
            historical_frees[p_start + tot_sz] = tot_free - tot_sz;
        }
        
        freed_allocs.erase(block_start);
        historical_frees.erase(block_start);
    }
    else {
        if ((tot_sz > SIZE_MAX - default_buffer.pos) || (default_buffer.pos + tot_sz > default_buffer.size)) {
            // Not enough space left in default buffer for allocation
            nfail++;
            return nullptr;
        }

        // Otherwise there is enough space; claim the next `sz` bytes
        block_start = &default_buffer.buffer[default_buffer.pos];
        default_buffer.pos += tot_sz;

        heap_max = (uintptr_t) block_start + tot_sz;
    }

    ntotal++;
    nactive++;
    total_size += sz_orig;
    active_size += tot_sz;
    active_sizes[block_start] = tot_sz;

    Header* h = reinterpret_cast<Header*>(block_start);
    h->req_sz = sz_orig;

    std::memset((unsigned char*)block_start + sizeof(Header), 0xAB, guard_sz);
    std::memset((unsigned char*)block_start + sizeof(Header) + guard_sz + sz_orig, 0xAB, guard_sz);

    ptr = (unsigned char*)block_start + sizeof(Header) + guard_sz;


    return ptr;
}


/// m61_free(ptr, file, line)
///    Frees the memory allocation pointed to by `ptr`. If `ptr == nullptr`,
///    does nothing. Otherwise, `ptr` must point to a currently active
///    allocation returned by `m61_malloc`. The free was called at location
///    `file`:`line`.

void m61_free(void* ptr, const char* file, int line) {
    // avoid uninitialized variable warnings
    (void) ptr, (void) file, (void) line;
    // Your code here. The handout code does nothing!
    if (!ptr) {
        return;
    }
    unsigned char* p = static_cast<unsigned char*>(ptr);
    unsigned char* start_p = p - guard_sz - sizeof(Header);
    unsigned char* heap_end = (unsigned char*) default_buffer.buffer + default_buffer.pos;

    // not in heap check
    if (p > heap_end) {
        fprintf(stderr,"MEMORY BUG: %s %d invalid free of pointer %p, not in heap\n", file, line, ptr);
        std::abort(); 
    }


    // check if ptr is already in one of the free allocs
    if (!historical_frees.empty()) {
        auto it = historical_frees.lower_bound(start_p);

        if (it != historical_frees.end() && start_p == (it -> first)) {
            fprintf(stderr,"%s%p%s", "invalid free of pointer ",ptr,", double free\n");
            std::abort();
        }
        else if (it != historical_frees.begin()) {
            auto prev_it = std::prev(it);
            unsigned char* prev_p = static_cast<unsigned char*>(prev_it -> first);
            if (start_p > prev_p && start_p < prev_p + (prev_it -> second)) {
                fprintf(stderr,"%s%p%s", "invalid free of pointer ",ptr,", double free\n");
                std::abort();
            }
        }

    }

    auto itA = active_sizes.find(start_p);
    if (itA == active_sizes.end()) { 
        fprintf(stderr, "MEMORY BUG: %s %d invalid free of pointer %p, not allocated\n", file, line, ptr);
        std::abort(); 
    }

        // check boundary write error
    Header* h = reinterpret_cast<Header*>(start_p);
    size_t req_sz = h -> req_sz;
    unsigned char* left_guard = start_p + sizeof(Header);
    unsigned char* right_guard = start_p + sizeof(Header) + guard_sz + req_sz;

    for (size_t i=0; i<guard_sz; i++) {
        if (*(left_guard + i) != 0xAB or *(right_guard + i) != 0xAB) {
            fprintf(stderr,"MEMORY BUG: %s %d detected wild write during free of pointer %p\n", file, line, ptr);
            std::abort();
        }
    }

    size_t tot_sz = itA -> second;
    active_sizes.erase(itA);

    nactive--;
    active_size = active_size - tot_sz;
    historical_frees[start_p] = tot_sz;


    if ((p + tot_sz) == heap_end) {
        default_buffer.pos -= tot_sz;
        heap_end -= tot_sz;
        // heap_max -= sz;
    

        while (!freed_allocs.empty()) {
            auto end_it = std::prev(freed_allocs.end());
            unsigned char* end_p = static_cast<unsigned char*>(end_it -> first);

            if (end_p + (end_it -> second) == heap_end) {
                default_buffer.pos -= (end_it -> second);
                heap_end -= (end_it -> second);
                // heap_max -= (end_it -> second);
                freed_allocs.erase(end_it);

            }
            else {
                break;
            }
        }
        return;
    }


    if (freed_allocs.empty()) {
        freed_allocs[start_p] = tot_sz;
        return;
        }

    auto iter = freed_allocs.lower_bound(start_p); // to avoid the for loop without UB

    if (iter == freed_allocs.end()) {
        auto prev_it = std::prev(iter);
        unsigned char* prev_p = static_cast<unsigned char*>(std::prev(iter) -> first);

        size_t prev_sz = prev_it -> second;
        if (prev_p + prev_sz == start_p) {
            (prev_it -> second) += tot_sz;
        }
        else {
            freed_allocs[start_p] = tot_sz;
        }
        return;
    }

    auto next_it = iter;
    unsigned char* next_p = static_cast<unsigned char*>(iter -> first);

    if (next_it == freed_allocs.begin()) {
        if (start_p + tot_sz == next_p) {
            freed_allocs[start_p] = (next_it -> second) + tot_sz;
            freed_allocs.erase(next_it); // can erase iterator directly, is cleaner
        }
        else {
            freed_allocs[start_p] = tot_sz;
        }
        return;
    }

    auto prev_it = std::prev(iter);
    unsigned char* prev_p = static_cast<unsigned char*>(prev_it -> first);

    if (start_p + tot_sz == next_p) {
        size_t next_sz = next_it -> second;
        freed_allocs[start_p] = next_sz + tot_sz;
        freed_allocs.erase(next_it);

        if (prev_p + (prev_it -> second) == start_p) {
            (prev_it -> second) += tot_sz + next_sz;
            freed_allocs.erase(std::next(prev_it));
        }
    }

    else if (prev_p + (prev_it -> second) == start_p) {
        (prev_it -> second) += tot_sz;
    }

    else {
        freed_allocs[start_p] = tot_sz;
    }
    
}





/// m61_calloc(count, sz, file, line)
///    Returns a pointer a fresh dynamic memory allocation big enough to
///    hold an array of `count` elements of `sz` bytes each. Returned
///    memory is initialized to zero. The allocation request was at
///    location `file`:`line`. Returns `nullptr` if out of memory; may
///    also return `nullptr` if `count == 0` or `size == 0`.

void* m61_calloc(size_t count, size_t sz, const char* file, int line) {
    // Your code here (not needed for first tests).
    if ((count == 0)||(sz == 0)) {
        return nullptr;
    }
    
    if (count > ((default_buffer.size - default_buffer.pos) / sz) || sz > ((default_buffer.size - default_buffer.pos) / count)) {
        nfail++;
        return nullptr;
    }

    void* ptr = m61_malloc(count * sz, file, line);
    if (ptr) {
        memset(ptr, 0, count * sz);
    }
    return ptr;
}


/// m61_get_statistics()
///    Return the current memory statistics.




m61_statistics m61_get_statistics() {
    // Your code here.
    // The handout code sets all statistics to enormous numbers.
    m61_statistics stats;
    memset(&stats, 0, sizeof(m61_statistics));
    stats.ntotal = ntotal;
    stats.nfail = nfail;
    stats.nactive = nactive;
    stats.active_size = active_size;
    stats.total_size = total_size;
    stats.heap_min = (uintptr_t) default_buffer.buffer;
    stats.heap_max = heap_max;

    return stats;
}


/// m61_print_statistics()
///    Prints the current memory statistics.

void m61_print_statistics() {
    m61_statistics stats = m61_get_statistics();
    printf("alloc count: active %10llu   total %10llu   fail %10llu\n",
           stats.nactive, stats.ntotal, stats.nfail);
    printf("alloc size:  active %10llu   total %10llu   fail %10llu\n",
           stats.active_size, stats.total_size, stats.fail_size);
}


/// m61_print_leak_report()
///    Prints a report of all currently-active allocated blocks of dynamic
///    memory.

void m61_print_leak_report() {
    // Your code here.
    for (auto it=active_sizes.begin(); it != active_sizes.end(); it++) {
        void* block_start = it -> first;
        unsigned char* p = (unsigned char*) block_start - guard_sz - sizeof(Header);
        size_t sz = reinterpret_cast<Header*>(block_start) -> req_sz;

        fprintf(stderr, "LEAK CHECK: allocated object %p with size %lu \n", p, sz);

    }
}
