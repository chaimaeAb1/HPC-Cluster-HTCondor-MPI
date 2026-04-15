#include <stdio.h>
#include <stdlib.h>
#include <mpi.h>
#include <unistd.h>

int main(int argc, char *argv[]) {
    int rank, size;
    long long local_sum = 0, global_sum = 0;
    int N = 100000;
    char hostname[256];
    
    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    
    // Obtenir le hostname
    gethostname(hostname, 256);
    
    // Calcul local
    int chunk = N / size;
    int start = rank * chunk + 1;
    int end = (rank == size - 1) ? N : start + chunk - 1;
    
    for (int i = start; i <= end; i++) {
        local_sum += i;
    }
    
    printf("Processus %d (exécuté sur %s): somme locale = %lld (de %d à %d)\n", 
           rank, hostname, local_sum, start, end);
    
    // Réduction
    MPI_Reduce(&local_sum, &global_sum, 1, MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);
    
    if (rank == 0) {
        printf("\n=== RÉSULTAT FINAL ===\n");
        printf("Somme totale parallèle = %lld\n", global_sum);
        printf("Calculé avec %d processus MPI\n", size);
    }
    
    MPI_Finalize();
    return 0;
}
