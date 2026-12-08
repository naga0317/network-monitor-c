#define _POSIX_C_SOURCE 200809L
#include "monitor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

static pthread_mutex_t cpu_lock = PTHREAD_MUTEX_INITIALIZER;
static unsigned long long previous_total, previous_idle;
static int have_previous_cpu;

static int read_cpu(double *percent) {
    FILE *f = fopen("/proc/stat", "r");
    if (!f) return -1;
    char line[512];
    unsigned long long user=0, nice=0, system=0, idle=0, iowait=0;
    unsigned long long irq=0, softirq=0, steal=0;
    if (!fgets(line, sizeof(line), f)) { fclose(f); return -1; }
    fclose(f);
    if (sscanf(line, "cpu %llu %llu %llu %llu %llu %llu %llu %llu",
               &user, &nice, &system, &idle, &iowait, &irq, &softirq, &steal) < 4)
        return -1;
    unsigned long long idle_all = idle + iowait;
    unsigned long long total = user + nice + system + idle + iowait + irq + softirq + steal;
    pthread_mutex_lock(&cpu_lock);
    if (!have_previous_cpu || total <= previous_total) {
        *percent = 0.0;
        have_previous_cpu = 1;
    } else {
        unsigned long long td = total - previous_total;
        unsigned long long id = idle_all - previous_idle;
        *percent = td ? 100.0 * (double)(td - id) / (double)td : 0.0;
    }
    previous_total = total;
    previous_idle = idle_all;
    pthread_mutex_unlock(&cpu_lock);
    return 0;
}

static int read_memory(system_stats_t *out) {
    FILE *f = fopen("/proc/meminfo", "r");
    if (!f) return -1;
    char key[64], unit[32];
    unsigned long long value, total=0, available=0, free_mem=0, buffers=0, cached=0;
    while (fscanf(f, "%63s %llu %31s", key, &value, unit) == 3) {
        if (!strcmp(key, "MemTotal:")) total = value;
        else if (!strcmp(key, "MemAvailable:")) available = value;
        else if (!strcmp(key, "MemFree:")) free_mem = value;
        else if (!strcmp(key, "Buffers:")) buffers = value;
        else if (!strcmp(key, "Cached:")) cached = value;
    }
    fclose(f);
    if (!available) available = free_mem + buffers + cached;
    out->mem_total_kb = total;
    out->mem_available_kb = available;
    out->mem_used_percent = total ?
        100.0 * (double)(total - (available > total ? total : available)) / (double)total : 0.0;
    return total ? 0 : -1;
}

static int read_uptime(double *uptime) {
    FILE *f = fopen("/proc/uptime", "r");
    if (!f) return -1;
    int rc = fscanf(f, "%lf", uptime);
    fclose(f);
    return rc == 1 ? 0 : -1;
}

static int read_network(system_stats_t *out) {
    FILE *f = fopen("/proc/net/dev", "r");
    if (!f) return -1;
    char line[512];
    fgets(line, sizeof(line), f);
    fgets(line, sizeof(line), f);
    while (fgets(line, sizeof(line), f) && out->interface_count < NM_MAX_INTERFACES) {
        char *colon = strchr(line, ':');
        if (!colon) continue;
        *colon = '\0';
        char *name = line;
        while (*name == ' ' || *name == '\t') name++;
        char *end = name + strlen(name);
        while (end > name && (end[-1] == ' ' || end[-1] == '\t')) *--end = '\0';
        if (!*name) continue;
        unsigned long long v[16] = {0};
        int n = sscanf(colon + 1,
            "%llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu",
            &v[0],&v[1],&v[2],&v[3],&v[4],&v[5],&v[6],&v[7],
            &v[8],&v[9],&v[10],&v[11],&v[12],&v[13],&v[14],&v[15]);
        if (n != 16) continue;
        network_interface_t *it = &out->interfaces[out->interface_count++];
        snprintf(it->name, sizeof(it->name), "%s", name);
        it->rx_bytes=v[0]; it->rx_packets=v[1]; it->rx_errors=v[2];
        it->tx_bytes=v[8]; it->tx_packets=v[9]; it->tx_errors=v[10];
    }
    fclose(f);
    return 0;
}

int collect_system_stats(system_stats_t *out) {
    if (!out) return -1;
    memset(out, 0, sizeof(*out));
    return (read_cpu(&out->cpu_percent) || read_memory(out) ||
            read_uptime(&out->uptime_seconds) || read_network(out)) ? -1 : 0;
}

void format_system_json(const system_stats_t *s, char *buf, size_t size) {
    snprintf(buf, size,
        "{\"hostname\":\"linux-host\",\"cpu_percent\":%.2f,"
        "\"memory_total_kb\":%llu,\"memory_available_kb\":%llu,"
        "\"memory_used_percent\":%.2f,\"uptime_seconds\":%.2f}",
        s->cpu_percent, s->mem_total_kb, s->mem_available_kb,
        s->mem_used_percent, s->uptime_seconds);
}

void format_stats_json(const system_stats_t *s, char *buf, size_t size) {
    size_t used = (size_t)snprintf(buf, size,
        "{\"cpu_percent\":%.2f,\"memory_used_percent\":%.2f,"
        "\"uptime_seconds\":%.2f,\"interfaces\":[",
        s->cpu_percent, s->mem_used_percent, s->uptime_seconds);
    for (size_t i=0; i<s->interface_count && used<size; i++) {
        const network_interface_t *it=&s->interfaces[i];
        int n=snprintf(buf+used, size-used,
            "%s{\"name\":\"%s\",\"rx_bytes\":%llu,\"rx_packets\":%llu,"
            "\"rx_errors\":%llu,\"tx_bytes\":%llu,\"tx_packets\":%llu,\"tx_errors\":%llu}",
            i ? "," : "", it->name, it->rx_bytes, it->rx_packets, it->rx_errors,
            it->tx_bytes, it->tx_packets, it->tx_errors);
        if (n<0 || (size_t)n>=size-used) break;
        used+=(size_t)n;
    }
    if (used<size) snprintf(buf+used, size-used, "]}");
}

void format_prometheus(const system_stats_t *s, char *buf, size_t size) {
    size_t used=(size_t)snprintf(buf,size,
        "# HELP network_monitor_cpu_usage_percent CPU utilization percentage\n"
        "# TYPE network_monitor_cpu_usage_percent gauge\n"
        "network_monitor_cpu_usage_percent %.2f\n"
        "# HELP network_monitor_memory_total_kilobytes Total RAM in kB\n"
        "# TYPE network_monitor_memory_total_kilobytes gauge\n"
        "network_monitor_memory_total_kilobytes %llu\n"
        "# HELP network_monitor_memory_available_kilobytes Available RAM in kB\n"
        "# TYPE network_monitor_memory_available_kilobytes gauge\n"
        "network_monitor_memory_available_kilobytes %llu\n"
        "# HELP network_monitor_memory_used_percent RAM utilization percentage\n"
        "# TYPE network_monitor_memory_used_percent gauge\n"
        "network_monitor_memory_used_percent %.2f\n"
        "# HELP network_monitor_system_uptime_seconds System uptime in seconds\n"
        "# TYPE network_monitor_system_uptime_seconds gauge\n"
        "network_monitor_system_uptime_seconds %.2f\n",
        s->cpu_percent,s->mem_total_kb,s->mem_available_kb,
        s->mem_used_percent,s->uptime_seconds);
    for (size_t i=0;i<s->interface_count && used<size;i++) {
        const network_interface_t *it=&s->interfaces[i];
        int n=snprintf(buf+used,size-used,
            "network_monitor_network_receive_bytes_total{interface=\"%s\"} %llu\n"
            "network_monitor_network_receive_packets_total{interface=\"%s\"} %llu\n"
            "network_monitor_network_receive_errors_total{interface=\"%s\"} %llu\n"
            "network_monitor_network_transmit_bytes_total{interface=\"%s\"} %llu\n"
            "network_monitor_network_transmit_packets_total{interface=\"%s\"} %llu\n"
            "network_monitor_network_transmit_errors_total{interface=\"%s\"} %llu\n",
            it->name,it->rx_bytes,it->name,it->rx_packets,it->name,it->rx_errors,
            it->name,it->tx_bytes,it->name,it->tx_packets,it->name,it->tx_errors);
        if (n<0 || (size_t)n>=size-used) break;
        used+=(size_t)n;
    }
}
