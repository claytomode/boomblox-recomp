/*
 * sigmatch: name known library functions in a GameCube/Wii DOL using a
 * Dolphin signature database (.dsy).
 *
 *   sigmatch main.dol totaldb.dsy > symbols.map
 *
 * Output lines are "ADDRESS SIZE NAME" (hex), the format DolRecomp's --map
 * and Dolphin's symbol loader accept.
 *
 * Candidates are every target of a `bl` instruction in the DOL's text
 * sections. For each candidate the opcode-only checksum Dolphin uses
 * (HashSignatureDB::ComputeCodeChecksum) is extended one instruction at a
 * time and looked up at every length the database contains. A match must
 * end in blr, an unconditional branch (tail call) or rfi, which rules out
 * most accidental prefix matches.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint32_t checksum, size;
    char name[128];
} Sig;

typedef struct {
    uint32_t off, addr, size;
} Section;

static uint8_t* dol;
static long dol_len;
static Section text[7];
static int ntext;
static Sig* sigs;
static uint32_t nsigs;
static uint32_t max_size;

/* Open-addressed hash of (checksum, size) -> sig index. */
static int32_t* table;
static uint32_t table_mask;

static uint32_t be32(const uint8_t* p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static uint32_t key_hash(uint32_t checksum, uint32_t size) {
    uint32_t h = checksum * 0x9E3779B1u ^ size * 0x85EBCA77u;
    return h ^ (h >> 15);
}

static void table_insert(uint32_t i) {
    uint32_t h = key_hash(sigs[i].checksum, sigs[i].size) & table_mask;
    while (table[h] >= 0) h = (h + 1) & table_mask;
    table[h] = (int32_t)i;
}

static int32_t table_find(uint32_t checksum, uint32_t size) {
    uint32_t h = key_hash(checksum, size) & table_mask;
    while (table[h] >= 0) {
        const Sig* s = &sigs[table[h]];
        if (s->checksum == checksum && s->size == size) return table[h];
        h = (h + 1) & table_mask;
    }
    return -1;
}

/* Dolphin's per-instruction contribution: opcode bits only. */
static uint32_t opcode_bits(uint32_t opcode) {
    uint32_t op = opcode & 0xFC000000u, op2 = 0, op3 = 0, aux = op >> 26;
    switch (aux) {
    case 4:
        op2 = opcode & 0x3Fu;
        if (op2 == 0 || op2 == 8 || op2 == 16 || op2 == 21 || op2 == 22) op3 = opcode & 0x7C0u;
        break;
    case 7: case 8: case 10: case 11: case 12: case 13: case 14: case 15:
        op2 = opcode & 0x03FF0000u;
        break;
    case 19: case 31: case 63:
        op2 = opcode & 0x7FFu;
        break;
    case 59:
        op2 = opcode & 0x3Fu;
        if (op2 < 16) op3 = opcode & 0x7C0u;
        break;
    default:
        if (aux >= 32 && aux < 56) op2 = opcode & 0x03FF0000u;
        break;
    }
    return op | op2 | op3;
}

static const uint8_t* text_ptr(uint32_t addr, uint32_t* remaining) {
    for (int i = 0; i < ntext; i++) {
        if (addr >= text[i].addr && addr < text[i].addr + text[i].size) {
            *remaining = text[i].addr + text[i].size - addr;
            return dol + text[i].off + (addr - text[i].addr);
        }
    }
    return NULL;
}

static int is_function_end(uint32_t ins) {
    if (ins == 0x4E800020u) return 1;                      /* blr */
    if (ins == 0x4C000064u) return 1;                      /* rfi */
    if ((ins & 0xFC000003u) == 0x48000000u) return 1;      /* b (tail call) */
    if (ins == 0x4E800420u) return 1;                      /* bctr (jump table/tail) */
    return 0;
}

static int cmp_u32(const void* a, const void* b) {
    uint32_t x = *(const uint32_t*)a, y = *(const uint32_t*)b;
    return x < y ? -1 : x > y;
}

int main(int argc, char** argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s main.dol totaldb.dsy > symbols.map\n", argv[0]);
        return 2;
    }

    FILE* f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 1; }
    fseek(f, 0, SEEK_END); dol_len = ftell(f); fseek(f, 0, SEEK_SET);
    dol = malloc(dol_len);
    if (fread(dol, 1, dol_len, f) != (size_t)dol_len) { fprintf(stderr, "short read\n"); return 1; }
    fclose(f);
    for (int i = 0; i < 7; i++) {
        uint32_t off = be32(dol + i * 4), addr = be32(dol + 0x48 + i * 4), size = be32(dol + 0x90 + i * 4);
        if (size) text[ntext++] = (Section){off, addr, size};
    }

    f = fopen(argv[2], "rb");
    if (!f) { perror(argv[2]); return 1; }
    uint32_t count = 0;
    if (fread(&count, 4, 1, f) != 1) { fprintf(stderr, "bad dsy\n"); return 1; }
    sigs = calloc(count, sizeof(Sig));
    nsigs = (uint32_t)fread(sigs, sizeof(Sig), count, f);
    fclose(f);

    uint32_t cap = 1;
    while (cap < nsigs * 2) cap <<= 1;
    table = malloc(cap * sizeof(int32_t));
    memset(table, 0xFF, cap * sizeof(int32_t));
    table_mask = cap - 1;
    for (uint32_t i = 0; i < nsigs; i++) {
        sigs[i].name[127] = 0;
        if (sigs[i].size < 8 || sigs[i].size % 4) continue;
        if (sigs[i].size > max_size) max_size = sigs[i].size;
        table_insert(i);
    }

    /* Collect bl targets. */
    uint32_t ncand = 0, capc = 1 << 16;
    uint32_t* cand = malloc(capc * sizeof(uint32_t));
    for (int s = 0; s < ntext; s++) {
        for (uint32_t o = 0; o + 4 <= text[s].size; o += 4) {
            uint32_t ins = be32(dol + text[s].off + o);
            if ((ins & 0xFC000003u) != 0x48000001u) continue;   /* bl */
            int32_t disp = (int32_t)(ins & 0x03FFFFFCu);
            if (disp & 0x02000000) disp -= 0x04000000;
            uint32_t target = text[s].addr + o + (uint32_t)disp;
            uint32_t rem;
            if (!text_ptr(target, &rem)) continue;
            if (ncand == capc) cand = realloc(cand, (capc *= 2) * sizeof(uint32_t));
            cand[ncand++] = target;
        }
    }
    qsort(cand, ncand, sizeof(uint32_t), cmp_u32);
    uint32_t uniq = 0;
    for (uint32_t i = 0; i < ncand; i++)
        if (!uniq || cand[uniq - 1] != cand[i]) cand[uniq++] = cand[i];

    uint32_t named = 0;
    for (uint32_t c = 0; c < uniq; c++) {
        uint32_t rem;
        const uint8_t* p = text_ptr(cand[c], &rem);
        uint32_t limit = rem < max_size ? rem : max_size;
        uint32_t sum = 0;
        int32_t best = -1;
        for (uint32_t n = 4; n <= limit; n += 4) {
            uint32_t ins = be32(p + n - 4);
            sum = ((sum << 17) & 0xFFFE0000u) | ((sum >> 15) & 0x0001FFFFu);
            sum ^= opcode_bits(ins);
            if (!is_function_end(ins)) continue;
            int32_t hit = table_find(sum, n);
            if (hit >= 0) best = hit;   /* keep the longest match */
        }
        if (best >= 0) {
            printf("%08X %08X %s\n", cand[c], sigs[best].size, sigs[best].name);
            named++;
        }
    }
    fprintf(stderr, "%u signatures, %u call targets, %u named\n", nsigs, uniq, named);
    return 0;
}
