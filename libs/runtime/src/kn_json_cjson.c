#include "cJSON.h"

#include <limits.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32) || defined(_WIN64)
#define KN_JSON_TLS __declspec(thread)
#else
#define KN_JSON_TLS __thread
#endif

typedef struct
{
    cJSON *value;
    int64_t integer;
    int exact_integer;
    int first_child;
    int child_count;
} KnJsonNode;

typedef struct
{
    cJSON *root;
    KnJsonNode *nodes;
    int *children;
    int count;
} KnJsonDocument;

static KN_JSON_TLS char g_kn_json_error[512];

void *__kn_gc_alloc(size_t size);

static void kn_json_set_error(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_kn_json_error, sizeof(g_kn_json_error), fmt, ap);
    g_kn_json_error[sizeof(g_kn_json_error) - 1] = 0;
    va_end(ap);
}

static void kn_json_clear_error(void)
{
    g_kn_json_error[0] = 0;
}

static const char *kn_json_safe(const char *text)
{
    return text ? text : "";
}

static char *kn_json_strdup_gc(const char *text)
{
    size_t len;
    char *copy;
    if (!text)
        text = "";
    len = strlen(text);
    copy = (char *)__kn_gc_alloc(len + 1);
    if (!copy)
        return 0;
    memcpy(copy, text, len + 1);
    return copy;
}

static int kn_json_count_nodes(const cJSON *node, int *count)
{
    const cJSON *child;
    if (*count == INT_MAX)
        return 0;
    ++*count;
    for (child = node->child; child; child = child->next)
        if (!kn_json_count_nodes(child, count))
            return 0;
    return 1;
}

/* IDs retain preorder numbering. Each container owns a contiguous range in
   children, so accessing its i-th child never walks siblings or scans IDs. */
static int kn_json_index_node(KnJsonDocument *doc, cJSON *node, int *next_child)
{
    int id = doc->count++;
    KnJsonNode *entry = &doc->nodes[id];
    int slot = *next_child;
    cJSON *child;
    entry->value = node;
    entry->exact_integer = 0;
    entry->first_child = slot;
    for (child = node->child; child; child = child->next)
        ++*next_child;
    entry->child_count = *next_child - slot;
    for (child = node->child; child; child = child->next)
        doc->children[slot++] = kn_json_index_node(doc, child, next_child);
    return id;
}

static cJSON *kn_json_doc_get(KnJsonDocument *doc, int node_id)
{
    if (!doc || node_id < 0 || node_id >= doc->count)
        return 0;
    return doc->nodes[node_id].value;
}

static int kn_json_child_id(KnJsonDocument *doc, int parent, int index)
{
    if (!doc || parent < 0 || parent >= doc->count ||
        index < 0 || index >= doc->nodes[parent].child_count)
        return -1;
    return doc->children[doc->nodes[parent].first_child + index];
}

static void kn_json_format_parse_error(const char *input, const char *error_ptr)
{
    ptrdiff_t offset = 0;
    char preview[96];
    size_t i = 0;
    if (error_ptr && input)
        offset = error_ptr - input;
    if (offset < 0)
        offset = 0;

    if (error_ptr)
    {
        while (*error_ptr && *error_ptr != '\r' && *error_ptr != '\n' && i + 1 < sizeof(preview))
            preview[i++] = *error_ptr++;
    }
    preview[i] = 0;

    if (preview[0])
        kn_json_set_error("JSON parse error at byte %lld near '%s'", (long long)offset, preview);
    else
        kn_json_set_error("JSON parse error at byte %lld", (long long)offset);
}

static int digit(char c) { return c >= '0' && c <= '9'; }

/* cJSON stores only double and saturating int. Match numeric tokens in
   source order to the preorder index, skipping strings (including keys).
   Never recover an integer by rounding a double. */
static const char *kn_json_check_tokens(KnJsonDocument *doc, const char *text, int printing)
{
    const char *p = text;
    int id = 0;
    while (*p) {
        if (*p == '"') {
            ++p;
            while (*p && *p != '"') {
                if ((unsigned char)*p < 32) return p;
                if (*p++ != '\\') continue;
                if (!*p) return p;
                if (*p == 'u') {
                    ++p;
                    if (strncmp(p, "0000", 4) == 0) return p - 2;
                    for (int i = 0; i < 4; ++i, ++p)
                        if (!digit(*p) && !(*p >= 'a' && *p <= 'f') &&
                            !(*p >= 'A' && *p <= 'F')) return p;
                } else ++p;
            }
            if (!*p) return p;
            ++p;
            continue;
        }
        if (!digit(*p) && *p != '-') {
            if ((unsigned char)*p < 32 && *p != '\n' && *p != '\r' && *p != '\t') return p;
            ++p;
            continue;
        }
        while (id < doc->count && !cJSON_IsNumber(doc->nodes[id].value)) ++id;
        if (id == doc->count) return p;
        KnJsonNode *entry = &doc->nodes[id++];
        const char *begin = p;
        int negative = *p == '-';
        if (negative) ++p;
        if (!digit(*p) || (*p == '0' && digit(p[1]))) return p;
        uint64_t n = 0, limit = (uint64_t)INT64_MAX + negative;
        int overflow = 0;
        while (digit(*p)) {
            unsigned d = (unsigned)(*p++ - '0');
            if (n > (limit - d) / 10) overflow = 1;
            else n = n * 10 + d;
        }
        int integral = *p != '.' && *p != 'e' && *p != 'E';
        if (*p == '.') {
            ++p;
            if (!digit(*p)) return p;
            while (digit(*p)) ++p;
        }
        if (*p == 'e' || *p == 'E') {
            ++p;
            if (*p == '+' || *p == '-') ++p;
            if (!digit(*p)) return p;
            while (digit(*p)) ++p;
        }
        if (!integral) continue;
        if (!overflow) {
            entry->exact_integer = 1;
            entry->integer = negative ? (n ? -(int64_t)(n - 1) - 1 : 0) : (int64_t)n;
        }
        if (printing) {
            size_t len = (size_t)(p - begin);
            char *raw = (char *)cJSON_malloc(len + 1);
            if (!raw) return begin;
            memcpy(raw, begin, len);
            raw[len] = 0;
            entry->value->valuestring = raw;
            entry->value->type = cJSON_Raw;
        }
    }
    return NULL;
}

static KnJsonDocument *kn_json_parse(const char *text, int printing)
{
    const char *error_ptr = 0;
    cJSON *root;
    KnJsonDocument *doc;
    int count = 0;
    int next_child = 0;

    kn_json_clear_error();
    if (!text)
    {
        kn_json_set_error("JSON text cannot be null");
        return 0;
    }

    root = cJSON_ParseWithOpts(text, &error_ptr, 1);
    if (!root)
    {
        kn_json_format_parse_error(text, error_ptr);
        return 0;
    }

    doc = (KnJsonDocument *)calloc(1, sizeof(KnJsonDocument));
    if (!doc)
    {
        cJSON_Delete(root);
        kn_json_set_error("Out of memory while creating JSON document");
        return 0;
    }

    doc->root = root;
    if (kn_json_count_nodes(root, &count) && (size_t)count <= SIZE_MAX / sizeof(*doc->nodes))
    {
        doc->nodes = (KnJsonNode *)malloc((size_t)count * sizeof(*doc->nodes));
        if (count > 1)
            doc->children = (int *)malloc((size_t)(count - 1) * sizeof(*doc->children));
    }
    if (!doc->nodes || (count > 1 && !doc->children))
    {
        cJSON_Delete(root);
        free(doc->nodes);
        free(doc->children);
        free(doc);
        kn_json_set_error("Out of memory while indexing JSON document");
        return 0;
    }
    kn_json_index_node(doc, root, &next_child);
    error_ptr = kn_json_check_tokens(doc, text, printing);
    if (error_ptr) {
        kn_json_format_parse_error(text, error_ptr);
        cJSON_Delete(root);
        free(doc->nodes);
        free(doc->children);
        free(doc);
        return NULL;
    }
    return doc;
}

void *__kn_json_doc_parse(const char *text)
{
    return kn_json_parse(text, 0);
}

void __kn_json_doc_free(void *handle)
{
    KnJsonDocument *doc = (KnJsonDocument *)handle;
    if (!doc)
        return;
    cJSON_Delete(doc->root);
    free(doc->nodes);
    free(doc->children);
    free(doc);
}

const char *__kn_json_last_error(void)
{
    return g_kn_json_error;
}

int __kn_json_doc_root(void *handle)
{
    KnJsonDocument *doc = (KnJsonDocument *)handle;
    if (!doc || doc->count <= 0)
        return -1;
    return 0;
}

int __kn_json_node_kind(void *handle, int node_id)
{
    KnJsonDocument *doc = (KnJsonDocument *)handle;
    cJSON *node = kn_json_doc_get(doc, node_id);
    double number;
    if (!node)
        return -1;
    if (cJSON_IsNull(node))
        return 0;
    if (cJSON_IsBool(node))
        return 1;
    if (cJSON_IsNumber(node))
    {
        if (doc->nodes[node_id].exact_integer) return 2;
        number = node->valuedouble;
        if (number >= (double)INT_MIN && number <= (double)INT_MAX && floor(number) == number)
            return 2;
        return 3;
    }
    if (cJSON_IsString(node))
        return 4;
    if (cJSON_IsObject(node))
        return 5;
    if (cJSON_IsArray(node))
        return 6;
    return -1;
}

int __kn_json_node_bool(void *handle, int node_id)
{
    KnJsonDocument *doc = (KnJsonDocument *)handle;
    cJSON *node = kn_json_doc_get(doc, node_id);
    if (!node || !cJSON_IsBool(node))
        return 0;
    return cJSON_IsTrue(node) ? 1 : 0;
}

int64_t __kn_json_node_int(void *handle, int node_id)
{
    KnJsonDocument *doc = (KnJsonDocument *)handle;
    cJSON *node = kn_json_doc_get(doc, node_id);
    if (!node || !cJSON_IsNumber(node))
        return 0;
    return doc->nodes[node_id].exact_integer ? doc->nodes[node_id].integer : node->valueint;
}

double __kn_json_node_float(void *handle, int node_id)
{
    KnJsonDocument *doc = (KnJsonDocument *)handle;
    cJSON *node = kn_json_doc_get(doc, node_id);
    if (!node || !cJSON_IsNumber(node))
        return 0.0;
    return node->valuedouble;
}

const char *__kn_json_node_string(void *handle, int node_id)
{
    KnJsonDocument *doc = (KnJsonDocument *)handle;
    cJSON *node = kn_json_doc_get(doc, node_id);
    if (!node || !cJSON_IsString(node))
        return "";
    return kn_json_strdup_gc(kn_json_safe(node->valuestring));
}

int __kn_json_object_count(void *handle, int node_id)
{
    KnJsonDocument *doc = (KnJsonDocument *)handle;
    cJSON *node = kn_json_doc_get(doc, node_id);
    if (!node || !cJSON_IsObject(node))
        return 0;
    return doc->nodes[node_id].child_count;
}

const char *__kn_json_object_key_at(void *handle, int node_id, int index)
{
    KnJsonDocument *doc = (KnJsonDocument *)handle;
    cJSON *node = kn_json_doc_get(doc, node_id);
    cJSON *child;
    if (!node || !cJSON_IsObject(node) || index < 0)
        return "";
    child = kn_json_doc_get(doc, kn_json_child_id(doc, node_id, index));
    if (!child || !child->string)
        return "";
    return kn_json_strdup_gc(child->string);
}

int __kn_json_object_value_at(void *handle, int node_id, int index)
{
    KnJsonDocument *doc = (KnJsonDocument *)handle;
    cJSON *node = kn_json_doc_get(doc, node_id);
    if (!node || !cJSON_IsObject(node) || index < 0)
        return -1;
    return kn_json_child_id(doc, node_id, index);
}

int __kn_json_array_count(void *handle, int node_id)
{
    KnJsonDocument *doc = (KnJsonDocument *)handle;
    cJSON *node = kn_json_doc_get(doc, node_id);
    if (!node || !cJSON_IsArray(node))
        return 0;
    return doc->nodes[node_id].child_count;
}

int __kn_json_array_item_at(void *handle, int node_id, int index)
{
    KnJsonDocument *doc = (KnJsonDocument *)handle;
    cJSON *node = kn_json_doc_get(doc, node_id);
    if (!node || !cJSON_IsArray(node) || index < 0)
        return -1;
    return kn_json_child_id(doc, node_id, index);
}

const char *__kn_json_format_text(const char *text, int pretty)
{
    KnJsonDocument *doc = kn_json_parse(text, 1);
    if (!doc) return NULL;
    char *printed = pretty ? cJSON_Print(doc->root) : cJSON_PrintUnformatted(doc->root);
    const char *result;
    __kn_json_doc_free(doc);

    if (!printed)
    {
        kn_json_set_error("Failed to format JSON text");
        return 0;
    }

    result = kn_json_strdup_gc(printed);
    free(printed);
    if (!result)
    {
        kn_json_set_error("Out of memory while copying formatted JSON text");
        return 0;
    }
    return result;
}

const char *__kn_json_format_number(double value)
{
    char buffer[64];
    cJSON number = {0};

    if (isnan(value) || isinf(value))
    {
        kn_json_set_error("JSON does not support NaN or Infinity");
        return 0;
    }

    number.type = cJSON_Number;
    cJSON_SetNumberValue(&number, value);
    if (!cJSON_PrintPreallocated(&number, buffer, sizeof(buffer), 0))
    {
        kn_json_set_error("Failed to format JSON number");
        return 0;
    }
    return kn_json_strdup_gc(buffer);
}
