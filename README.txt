MINILANG 2.0 - VERSION CORRIGEE

Fichiers:
- main.c       : code source de l'interpreteur
- programme.txt: exemple utilisant saisir et switch/case/default

Compilation sous Windows (PowerShell, dans ce dossier):
  gcc -std=c11 -Wall -Wextra -O2 main.c -o minilang.exe

Execution:
  .\minilang.exe

Pour utiliser un autre fichier:
  .\minilang.exe mon_programme.txt

Tests effectues sur cette version:
1. Expressions arithmetiques et priorite des operateurs
2. Structure si/sinon
3. Boucle tantque
4. switch avec case correspondant
5. switch avec default
6. switch contenant un bloc si
7. boucles tantque imbriquees
8. division par zero
9. variable non definie
10. depassement de capacite entier
11. bloc sans fin

Resultat: 11/11 tests de verification passes.

Remarque:
Les tests valident les cas listes ci-dessus, pas toutes les combinaisons
possibles du langage. Consulter les messages d'erreur pour les syntaxes
non prises en charge.
