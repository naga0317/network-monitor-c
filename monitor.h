#ifndef MONITOR_H
#define MONITOR_H

#include <stddef.h>

#define NM_MAX_INTERFACES 64
#define NM_NAME_LEN 32

typedef struct {
    char name[NM_NAME_LEN];
    unsigned long long rx_bytes;
    unsigned long long rx_packets;
    unsigned long long rx_errors;
    unsigned long long tx_bytes;
    unsigned long long tx_packets;
    unsigned long long tx_errors;
} network_interface_t;

typedef struct {
    double cpu_percent;
    unsigned long long mem_total_kb;
    unsigned long long mem_available_kb;
    double mem_used_percent;
    double uptime_seconds;
    network_interface_t interfaces[NM_MAX_INTERFACES];
    size_t interface_count;
} system_stats_t;

int collect_system_stats(system_stats_t *out);
void format_system_json(const system_stats_t *s, char *buf, size_t size);
void format_stats_json(const system_stats_t *s, char *buf, size_t size);
void format_prometheus(const system_stats_t *s, char *buf, size_t size);

#endif
