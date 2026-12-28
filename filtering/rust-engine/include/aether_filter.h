// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

// C interface of the Rust filtering engine. Keep in step with src/lib.rs.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct AetherFilter AetherFilter;

// Bytes owned by Rust; release with aether_bytes_free().
typedef struct AetherBytes {
    uint8_t *data;
    size_t len;
} AetherBytes;

enum { AETHER_VERDICT_BLOCK = 1, AETHER_VERDICT_EXCEPTION = 2, AETHER_VERDICT_IMPORTANT = 4 };
enum { AETHER_RULE_INVALID = 0, AETHER_RULE_NETWORK = 1, AETHER_RULE_COSMETIC = 2, AETHER_RULE_IGNORED = 3 };

AetherFilter *aether_filter_new(const uint8_t *plain, size_t plain_len,
                                const uint8_t *builtin, size_t builtin_len,
                                const uint8_t *trusted, size_t trusted_len);
AetherFilter *aether_filter_deserialize(const uint8_t *data, size_t len);
AetherBytes aether_filter_serialize(const AetherFilter *filter);
void aether_filter_free(AetherFilter *filter);
void aether_bytes_free(AetherBytes value);

uint32_t aether_filter_check(const AetherFilter *filter,
                             const uint8_t *url, size_t url_len,
                             const uint8_t *source, size_t source_len,
                             const uint8_t *kind, size_t kind_len,
                             const uint8_t *method, size_t method_len,
                             bool report_exceptions,
                             AetherBytes *rewritten);
AetherBytes aether_filter_cosmetics(const AetherFilter *filter, const uint8_t *url, size_t url_len);
AetherBytes aether_filter_generic_selectors(const AetherFilter *filter, const uint8_t *query, size_t query_len);
AetherBytes aether_registrable_domain(const uint8_t *host, size_t host_len);
uint32_t aether_rule_kind(const uint8_t *rule, size_t rule_len);
AetherBytes aether_list_summary(const uint8_t *list, size_t len);

#ifdef __cplusplus
}
#endif
