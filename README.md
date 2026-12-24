# MiniLang 2.0

MiniLang est un interpréteur de langage de programmation simplifié, développé en langage C.

Ce projet pédagogique a pour objectif de concevoir et de réaliser un interpréteur capable d'analyser, de vérifier et d'exécuter des instructions écrites dans un langage de programmation simplifié.

## 1. Fonctionnalités principales

MiniLang prend en charge les fonctionnalités suivantes :

- Déclaration et gestion des variables entières.
- Affectation de valeurs aux variables.
- Évaluation des expressions arithmétiques avec respect des priorités opératoires.
- Utilisation des opérateurs arithmétiques : `+`, `-`, `*`, `/` et `%`.
- Instructions d'entrée et de sortie : `saisir` et `afficher`.
- Structures conditionnelles : `si` et `sinon`.
- Structures répétitives : `tantque`.
- Structure de sélection : `switch`, `case` et `default`.
- Opérateurs de comparaison : `==`, `!=`, `<`, `>`, `<=` et `>=`.
- Détection et gestion de certaines erreurs d'exécution et de syntaxe.

## 2. Technologies utilisées

- Langage C : développement de l'interpréteur.
- GCC : compilation du programme.
- Git : gestion des versions.
- GitHub: hébergement et partage du code source.

## 3. Structure du projet

```text
MiniLang/
├── main.c
├── programme.txt
└── README.md
```

- `main.c` : contient le code source de l'interpréteur.
- `programme.txt` : contient un exemple de programme écrit en MiniLang.
- `README.md` : présente le projet et explique son utilisation.

## 4. Compilation

Pour compiler le projet sous Windows à l'aide de GCC, exécuter la commande suivante dans le terminal :

```bash
gcc -std=c11 -Wall -Wextra -O2 main.c -o minilang.exe
```

## 5. Exécution

Pour lancer l'interpréteur :

```powershell
.\minilang.exe
```

Pour exécuter un fichier source spécifique :

```powershell
.\minilang.exe mon_programme.txt
```

## 6. Exemple de programme MiniLang

Voici un exemple simple utilisant une structure conditionnelle :

```text
age = 20

si age >= 18 alors
    afficher "Majeur"
sinon
    afficher "Mineur"
fin
```

**Résultat attendu :**

```text
Majeur
```

## 7. Tests et validation

Selon les tests documentés dans le projet, 11 tests de vérification ont été réussis. Ils couvrent notamment :

- Les expressions arithmétiques et les priorités opératoires.
- Les structures conditionnelles.
- Les boucles et les structures imbriquées.
- Le fonctionnement des instructions `switch`, `case` et `default`.
- La détection de la division par zéro.
- La gestion des variables non définies.
- La détection des dépassements de capacité des entiers.
- La détection des blocs incomplets.

Les tests réalisés couvrent les cas mentionnés ci-dessus et ne garantissent pas nécessairement le bon fonctionnement de toutes les combinaisons possibles du langage.

## 8. Auteur

Adil Belaicher

Étudiant en première année du cycle ingénieur en Génie Informatique.

Spécialité : Cybersécurité et Cyberdéfense.

GitHub : [belaicheradil-arch](https://github.com/belaicheradil-arch)

---

MiniLang 2.0 — Projet pédagogique de conception et de développement d'un interpréteur en langage C.
