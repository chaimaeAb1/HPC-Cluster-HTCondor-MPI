#!/bin/bash
set -e

echo "=== Test MPI multi-nœuds via HTCondor ==="
echo "Utilisateur: $(whoami)"
echo "Nœud: $(hostname)"
echo "Répertoire: $(pwd)"
date
echo ""

# Définir PATH et HOME correctement
export PATH=/usr/bin:/bin:/usr/local/bin:$PATH
export HOME=$(pwd)

# Vérifier que sum_parallel existe
if [ ! -f "./sum_parallel" ]; then
    echo "ERREUR: sum_parallel introuvable"
    exit 1
fi

chmod +x ./sum_parallel

# Liste des slaves
NODES="condor-slave1
condor-slave2"

echo "Nœuds MPI utilisés:"
echo "$NODES"
echo ""

# Créer le hostfile avec l'utilisateur hpc
HOSTFILE=hosts_auto
: > "$HOSTFILE"
for n in $NODES; do
  echo "hpc@$n slots=2" >> "$HOSTFILE"
done


echo "Hostfile généré:"
cat "$HOSTFILE"
echo ""

# Configurer SSH avec les clés ed25519
mkdir -p .ssh
chmod 700 .ssh

# Copier les clés ed25519 transférées par HTCondor
cp id_ed25519 .ssh/
cp id_ed25519.pub .ssh/
chmod 600 .ssh/id_ed25519
chmod 644 .ssh/id_ed25519.pub
echo "✓ Clés SSH ed25519 configurées"

# Configuration SSH
cat > .ssh/config << 'EOF'
Host *
    StrictHostKeyChecking no
    UserKnownHostsFile=/dev/null
    BatchMode yes
    User hpc
    IdentityFile .ssh/id_ed25519
EOF
chmod 600 .ssh/config

# Test de connexion SSH
echo ""
echo "Test connexion SSH vers les slaves:"
for n in $NODES; do
  if /usr/bin/ssh -i .ssh/id_ed25519 -o ConnectTimeout=5 -o StrictHostKeyChecking=no -o BatchMode=yes hpc@$n "hostname" 2>/dev/null; then
    echo "  ✓ $n : OK"
  else
    echo "  ✗ $n : ÉCHEC"
  fi
done
echo ""

# Lancer MPI
echo "Lancement de mpirun..."
mpirun -np 4 \
  --mca plm_rsh_agent /usr/bin/ssh \
  --mca plm_rsh_args "-i $(pwd)/.ssh/id_ed25519 -o StrictHostKeyChecking=no -o BatchMode=yes" \
  --hostfile "$HOSTFILE" \
  --prefix /usr \
  /home/hpc/sum_parallel

echo ""
echo "=== Job terminé avec succès ==="
date
