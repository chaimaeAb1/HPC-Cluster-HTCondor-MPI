#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mpi.h>
#include <unistd.h>

#define MAX_RECORD 131072 
#define MAX_TYPES 128
#define TYPE_LEN 256

typedef struct {
    char type[TYPE_LEN];
    int count;
} AttackCount;

// Lit un enregistrement CSV complet (peut contenir des \n dans les guillemets)
// Retourne 1 si succès, 0 si fin de fichier
static int read_csv_record(FILE *f, char *buffer, size_t buf_size) {
    size_t pos = 0;
    int in_quotes = 0;
    int c;

    while ((c = fgetc(f)) != EOF && pos < buf_size - 1) {
        buffer[pos++] = c;

        if (c == '"') {
            // Gérer les guillemets échappés ""
            int next = fgetc(f);
            if (next == '"' && in_quotes) {
                buffer[pos++] = next;
                continue;
            } else if (next != EOF) {
                ungetc(next, f);
            }
            in_quotes = !in_quotes;
        } else if (c == '\n' && !in_quotes) {
            // Fin de l'enregistrement
            buffer[pos] = '\0';
            return 1;
        }
    }

    if (pos > 0) {
        buffer[pos] = '\0';
        return 1;
    }
    return 0;  // EOF
}

// Extrait le Nième champ d'un enregistrement CSV
static int get_field(const char *record, int field_idx, char *out, size_t out_sz) {
    int idx = 0;
    int in_quotes = 0;
    const char *p = record;
    const char *field_start = p;

    while (*p) {
        if (*p == '"') {
            // Gérer ""
            if (in_quotes && p[1] == '"') {
                p += 2;
                continue;
            }
            in_quotes = !in_quotes;
            p++;
        } else if (*p == ',' && !in_quotes) {
            if (idx == field_idx) {
                size_t len = p - field_start;
                if (len >= out_sz) len = out_sz - 1;
                memcpy(out, field_start, len);
                out[len] = '\0';
                return 1;
            }
            idx++;
            p++;
            field_start = p;
        } else {
            p++;
        }
    }

    // Dernier champ
    if (idx == field_idx) {
        size_t len = p - field_start;
        if (len >= out_sz) len = out_sz - 1;
        memcpy(out, field_start, len);
        out[len] = '\0';
        return 1;
    }

    return 0;
}

static void clean_field(char *s) {
    // Enlever espaces et guillemets début/fin
    char *start = s;
    while (*start && (*start == ' ' || *start == '\t' || *start == '"'))
        start++;
    
    if (start != s) {
        memmove(s, start, strlen(start) + 1);
    }
    
    // Trim fin
    size_t len = strlen(s);
    while (len > 0 && (s[len-1] == ' ' || s[len-1] == '\t' || 
                       s[len-1] == '"' || s[len-1] == '\n' || s[len-1] == '\r'))
        len--;
    s[len] = '\0';

    // Remplacer les guillemets doublés "" par "
    char *src = s, *dst = s;
    while (*src) {
        if (src[0] == '"' && src[1] == '"') {
            *dst++ = '"';
            src += 2;
        } else {
            *dst++ = *src++;
        }
    }
    *dst = '\0';
}

static void add_count(AttackCount *arr, int *n, const char *type) {
    for (int i = 0; i < *n; i++) {
        if (strcmp(arr[i].type, type) == 0) {
            arr[i].count++;
            return;
        }
    }
    if (*n < MAX_TYPES) {
        strncpy(arr[*n].type, type, TYPE_LEN - 1);
        arr[*n].type[TYPE_LEN - 1] = '\0';
        arr[*n].count = 1;
        (*n)++;
    }
}

int main(int argc, char *argv[]) {
    int rank, size;
    char hostname[256];

    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    gethostname(hostname, sizeof(hostname));

    if (size != 8) {
        if (rank == 0) 
            fprintf(stderr, "ERREUR: ce programme nécessite 8 processus MPI.\n");
        MPI_Finalize();
        return 1;
    }

    char filename[128];
    snprintf(filename, sizeof(filename), "chunk_%d.csv", rank);

    FILE *f = fopen(filename, "r");
    if (!f) {
        fprintf(stderr, "[rank %d] ERREUR: impossible d'ouvrir %s\n", rank, filename);
        MPI_Finalize();
        return 1;
    }

    char *record = malloc(MAX_RECORD);
    if (!record) {
        fprintf(stderr, "[rank %d] ERREUR: allocation mémoire\n", rank);
        fclose(f);
        MPI_Finalize();
        return 1;
    }

    // Lire l'en-tête
    if (!read_csv_record(f, record, MAX_RECORD)) {
        fprintf(stderr, "[rank %d] ERREUR: fichier vide\n", rank);
        free(record);
        fclose(f);
        MPI_Finalize();
        return 1;
    }

    if (rank == 0) {
        printf("[rank 0] En-tête lu, traitement des données...\n\n");
    }

    // Attack Type est le champ 13 (14ème colonne)
    const int attack_idx = 13;

    AttackCount local[MAX_TYPES];
    int local_n = 0;

    int records_read = 0;
    int records_valid = 0;
    int records_empty = 0;

    // Lire les enregistrements
    while (read_csv_record(f, record, MAX_RECORD)) {
        records_read++;

        char field[TYPE_LEN];
        if (get_field(record, attack_idx, field, sizeof(field))) {
            clean_field(field);
            
            if (field[0] == '\0') {
                records_empty++;
            } else {
                add_count(local, &local_n, field);
                records_valid++;
            }
        }
    }

    free(record);
    fclose(f);

    // Communication MPI
    if (rank == 0) {
        AttackCount global[MAX_TYPES * 8];
        int global_n = 0;

        long long total_read = records_read;
        long long total_valid = records_valid;
        long long total_empty = records_empty;

        // Ajouter local
        for (int i = 0; i < local_n; i++) {
            global[global_n++] = local[i];
        }

        // Recevoir des autres
        for (int p = 1; p < size; p++) {
            int recv_n, recv_read, recv_valid, recv_empty;

            MPI_Recv(&recv_n, 1, MPI_INT, p, 10, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            MPI_Recv(&recv_read, 1, MPI_INT, p, 11, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            MPI_Recv(&recv_valid, 1, MPI_INT, p, 12, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            MPI_Recv(&recv_empty, 1, MPI_INT, p, 13, MPI_COMM_WORLD, MPI_STATUS_IGNORE);

            total_read += recv_read;
            total_valid += recv_valid;
            total_empty += recv_empty;

            for (int i = 0; i < recv_n; i++) {
                AttackCount tmp;
                MPI_Recv(&tmp, sizeof(AttackCount), MPI_BYTE, p, 14, MPI_COMM_WORLD, MPI_STATUS_IGNORE);

                int found = 0;
                for (int j = 0; j < global_n; j++) {
                    if (strcmp(global[j].type, tmp.type) == 0) {
                        global[j].count += tmp.count;
                        found = 1;
                        break;
                    }
                }
                if (!found && global_n < MAX_TYPES * 8) {
                    global[global_n++] = tmp;
                }
            }
        }

        // Trier par nombre décroissant
        for (int i = 0; i < global_n - 1; i++) {
            for (int j = 0; j < global_n - i - 1; j++) {
                if (global[j].count < global[j + 1].count) {
                    AttackCount temp = global[j];
                    global[j] = global[j + 1];
                    global[j + 1] = temp;
                }
            }
        }

        // Afficher résultats
        printf("========================================\n");
        printf("   RÉSULTATS FINAUX (MPI) \n");
        printf("========================================\n");
        printf("Total enregistrements lus : %lld\n", total_read);
        printf("Avec type d'attaque       : %lld\n", total_valid);
        printf("Champ vide (ignorés)      : %lld\n\n", total_empty);

        printf("Types d'attaques détectés (%d types):\n", global_n);
        printf("----------------------------------------\n");
        
        for (int i = 0; i < global_n; i++) {
            printf("%-25s : %7d attaques\n", global[i].type, global[i].count);
        }

        printf("========================================\n");
        long long sum = 0;
        for (int i = 0; i < global_n; i++) sum += global[i].count;
        printf("TOTAL                     : %7lld attaques\n", sum);
        printf("========================================\n");

    } else {
        MPI_Send(&local_n, 1, MPI_INT, 0, 10, MPI_COMM_WORLD);
        MPI_Send(&records_read, 1, MPI_INT, 0, 11, MPI_COMM_WORLD);
        MPI_Send(&records_valid, 1, MPI_INT, 0, 12, MPI_COMM_WORLD);
        MPI_Send(&records_empty, 1, MPI_INT, 0, 13, MPI_COMM_WORLD);

        for (int i = 0; i < local_n; i++) {
            MPI_Send(&local[i], sizeof(AttackCount), MPI_BYTE, 0, 14, MPI_COMM_WORLD);
        }
    }

    printf("[rank %d sur %s] %s: enreg=%d valides=%d vides=%d types=%d\n",
           rank, hostname, filename, records_read, records_valid, records_empty, local_n);

    MPI_Finalize();
    return 0;
}
