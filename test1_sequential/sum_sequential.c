#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>

int main() {
    clock_t start = clock();

    long long sum = 0;
    for (int i = 1; i <= 100000; i++) {
        sum += i;
    }

    clock_t end = clock();
    double time_spent = (double)(end - start) / CLOCKS_PER_SEC;

    char host[256];
    memset(host, 0, sizeof(host));
    if (gethostname(host, sizeof(host) - 1) != 0) {
        snprintf(host, sizeof(host), "unknown-host");
    }

    printf("=== Sommation Séquentielle ===\n");
    printf("Somme de 1 à 100000 = %lld\n", sum);
    printf("Temps d'exécution: %.6f secondes\n", time_spent);
    printf("Exécuté sur: %s\n", host);

    return 0;
}
