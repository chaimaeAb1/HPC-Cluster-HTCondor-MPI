#!/bin/bash
set -e

echo "=== Test 3: Traitement CSV avec MPI via HTCondor ==="
echo "Utilisateur: $(whoami)"
echo "Nœud: $(hostname)"
echo "Répertoire: $(pwd)"
date
echo ""

# Définir PATH et HOME
export PATH=/usr/bin:/bin:/usr/local/bin:$PATH
export HOME=$(pwd)

# Vérifier l'exécutable
if [ ! -f "./process_csv_mpi" ]; then
    echo "ERREUR: process_csv_mpi introuvable"
    exit 1
fi
chmod +x ./process_csv_mpi

# Configuration avec nombre réel de CPUs (4 + 2 + 2 = 8)
HOSTFILE=hostfile
: > "$HOSTFILE"

# Master avec 4 CPUs
echo "hpc@condor-master slots=4" >> "$HOSTFILE"

# Slaves avec 2 CPUs chacun
echo "hpc@condor-slave1 slots=2" >> "$HOSTFILE"
echo "hpc@condor-slave2 slots=2" >> "$HOSTFILE"

echo "Hostfile généré (configuration réelle des CPUs):"
cat "$HOSTFILE"
echo ""

# Configurer SSH
mkdir -p .ssh
chmod 700 .ssh
cp id_ed25519 .ssh/
cp id_ed25519.pub .ssh/
chmod 600 .ssh/id_ed25519
chmod 644 .ssh/id_ed25519.pub

cat > .ssh/config << 'EOF'
Host *
    StrictHostKeyChecking no
    UserKnownHostsFile=/dev/null
    BatchMode yes
    IdentityFile .ssh/id_ed25519
EOF
chmod 600 .ssh/config

echo "✓ Configuration SSH terminée"
echo ""

# Lancer MPI avec 8 processus
# Les CSV sont déjà sur /home/hpc/ de chaque nœud
echo "Lancement de mpirun avec 8 processus..."
echo "Répertoire de travail: /home/hpc"
echo ""

mpirun -np 8 \
  --mca plm_rsh_agent /usr/bin/ssh \
  --mca plm_rsh_args "-i $(pwd)/.ssh/id_ed25519 -o StrictHostKeyChecking=no -o BatchMode=yes -o ForwardX11=no -x" \
  --mca orte_rsh_agent "ssh -o ForwardX11=no" \
  --hostfile "$HOSTFILE" \
  --prefix /usr \
  --wdir /home/hpc \
/home/hpc/process_csv_mpi
echo ""
echo "=== Job terminé avec succès ==="
date
