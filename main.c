/*
 * MiniLang 2.0 - interpreteur d'un petit langage en francais.
 * Compilation : gcc -std=c11 -Wall -Wextra -O2 main.c -o minilang
 * Usage       : minilang [fichier]        (par defaut : programme.txt)
 */
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif

#define MAX_VARIABLES 100
#define MAX_LINES 500
#define MAX_LENGTH 200          /* 199 octets utiles par ligne            */
#define MAX_NAME 50             /* 49 caracteres utiles par nom           */
#define MAX_LOOP 10000          /* iterations maximales d'une boucle      */
#define MAX_TOTAL_LOOP 1000000L /* total, pour les boucles imbriquees     */

/* =====================================
   STRUCTURES ET VARIABLES GLOBALES
   ===================================== */

typedef struct {
    char nom[MAX_NAME];
    int valeur;
} Variable;

typedef enum {
    L_VIDE, L_SI, L_TANTQUE, L_SWITCH, L_SINON,
    L_CASE, L_DEFAULT, L_FIN, L_SIMPLE
} TypeLigne;

static Variable variables[MAX_VARIABLES];
static int nombreVariables = 0;

static char lignes[MAX_LINES][MAX_LENGTH]; /* normalisees et sans marges */
static int nombreLignes = 0;

static int nombreErreurs = 0;
static int ligneCourante = 0;   /* indice de la ligne executee */
static long totalIterations = 0;
static int arretDemande = 0;

/* =====================================
   OUTILS
   ===================================== */

/* Affiche une erreur precedee du numero de la ligne courante. */
static void erreur(const char *format, ...)
{
    va_list args;

    printf("Erreur ligne %d: ", ligneCourante + 1);
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    printf("\n");
    nombreErreurs++;
}

static char *trim(char *s)
{
    size_t n;

    while (isspace((unsigned char)*s))
        s++;
    n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1]))
        s[--n] = '\0';
    return s;
}

/* Vrai si s commence par le mot entier "mot", suivi d'un separateur. */
static int motCle(const char *s, const char *mot, const char *separateurs)
{
    size_t n = strlen(mot);

    if (strncmp(s, mot, n) != 0)
        return 0;
    return s[n] == '\0' || isspace((unsigned char)s[n]) ||
           strchr(separateurs, s[n]) != NULL;
}

static TypeLigne typeLigne(const char *s)
{
    if (*s == '\0' || *s == '#')          return L_VIDE;
    if (motCle(s, "si", "("))             return L_SI;
    if (motCle(s, "tantque", "("))        return L_TANTQUE;
    if (motCle(s, "switch", "("))         return L_SWITCH;
    if (motCle(s, "case", "("))           return L_CASE;
    if (motCle(s, "default", ":"))        return L_DEFAULT;
    if (strcmp(s, "fin") == 0)            return L_FIN;
    if (strcmp(s, "sinon") == 0 ||
        strcmp(s, "sinon faire") == 0)    return L_SINON;
    return L_SIMPLE;
}

/*
 * Extrait la partie situee entre le mot-cle (longueur "debut") et le mot
 * final "dernier" ("alors" ou "faire"). Le mot final doit terminer la ligne,
 * ce qui permet des variables comme "alors1".
 */
static int extraireCondition(const char *ligne, size_t debut,
                             const char *dernier, char *sortie)
{
    size_t n = strlen(ligne), m = strlen(dernier);
    char tampon[MAX_LENGTH];
    char avant;

    if (n <= debut + m || strcmp(ligne + n - m, dernier) != 0)
        return 0;
    avant = ligne[n - m - 1];
    if (!isspace((unsigned char)avant) && avant != ')')
        return 0;
    memcpy(tampon, ligne + debut, n - m - debut);
    tampon[n - m - debut] = '\0';
    strcpy(sortie, trim(tampon));   /* plus court que la ligne */
    return *sortie != '\0';
}

/* Extrait l'expression de "case X:". */
static int extraireCase(const char *ligne, char *sortie)
{
    size_t n = strlen(ligne);
    char tampon[MAX_LENGTH];

    if (n < 6 || ligne[n - 1] != ':')
        return 0;
    memcpy(tampon, ligne + 4, n - 5);
    tampon[n - 5] = '\0';
    strcpy(sortie, trim(tampon));
    return *sortie != '\0';
}

/* =====================================
   VARIABLES
   ===================================== */

static int nomVariableValide(const char *nom)
{
    static const char *reserves[] = {
        "afficher", "saisir", "scanf", "si", "alors", "sinon",
        "tantque", "faire", "switch", "case", "default", "fin"
    };
    size_t i;

    if (!(isalpha((unsigned char)nom[0]) || nom[0] == '_'))
        return 0;
    for (i = 1; nom[i] != '\0'; i++)
        if (!(isalnum((unsigned char)nom[i]) || nom[i] == '_'))
            return 0;
    if (i >= MAX_NAME)
        return 0;
    for (i = 0; i < sizeof(reserves) / sizeof(reserves[0]); i++)
        if (strcmp(nom, reserves[i]) == 0)
            return 0;
    return 1;
}

static int chercherVariable(const char *nom)
{
    int i;

    for (i = 0; i < nombreVariables; i++)
        if (strcmp(variables[i].nom, nom) == 0)
            return i;
    return -1;
}

/* "nom" doit avoir ete valide par nomVariableValide. */
static void definirVariable(const char *nom, int valeur)
{
    int index = chercherVariable(nom);

    if (index == -1) {
        if (nombreVariables >= MAX_VARIABLES) {
            erreur("trop de variables (maximum %d).", MAX_VARIABLES);
            return;
        }
        index = nombreVariables++;
        snprintf(variables[index].nom, MAX_NAME, "%s", nom);
    }
    variables[index].valeur = valeur;
}

/* =====================================
   PARSER DES EXPRESSIONS
   Priorite: parentheses, signes, * / %, + -
   Calcul en long long avec controle des limites d'un int.
   ===================================== */

static const char *curseur;
static int erreurExpression;

/* Ne signale que la premiere erreur d'une expression. */
static long long echec(const char *message)
{
    if (!erreurExpression)
        erreur("%s", message);
    erreurExpression = 1;
    return 0;
}

static long long verifierLimites(long long v)
{
    if (v < INT_MIN || v > INT_MAX)
        return echec("depassement de capacite (nombre trop grand).");
    return v;
}

static void ignorerEspaces(void)
{
    while (isspace((unsigned char)*curseur))
        curseur++;
}

static long long parserExpression(void);

static long long parserFacteur(void)
{
    ignorerEspaces();

    if (*curseur == '(') {
        long long valeur;

        curseur++;
        valeur = parserExpression();
        if (erreurExpression)
            return 0;
        ignorerEspaces();
        if (*curseur != ')')
            return echec("parenthese ')' manquante.");
        curseur++;
        return valeur;
    }

    if (*curseur == '-') {
        curseur++;
        return -parserFacteur();
    }

    if (*curseur == '+') {
        curseur++;
        return parserFacteur();
    }

    if (isdigit((unsigned char)*curseur)) {
        char *fin;
        long long valeur;

        errno = 0;
        valeur = strtoll(curseur, &fin, 10);
        curseur = fin;
        /* INT_MAX + 1 est tolere ici pour pouvoir ecrire -2147483648. */
        if (errno == ERANGE || valeur > (long long)INT_MAX + 1)
            return echec("nombre trop grand.");
        return valeur;
    }

    if (isalpha((unsigned char)*curseur) || *curseur == '_') {
        char nom[MAX_NAME];
        size_t i = 0;
        int index;

        while (isalnum((unsigned char)*curseur) || *curseur == '_') {
            if (i >= MAX_NAME - 1)
                return echec("nom de variable trop long.");
            nom[i++] = *curseur++;
        }
        nom[i] = '\0';
        index = chercherVariable(nom);
        if (index == -1) {
            erreur("variable '%s' non definie.", nom);
            erreurExpression = 1;
            return 0;
        }
        return variables[index].valeur;
    }

    return echec("expression invalide (valeur attendue).");
}

static long long parserTerme(void)
{
    long long valeur = parserFacteur();

    while (!erreurExpression) {
        long long droite;
        char op;

        ignorerEspaces();
        op = *curseur;
        if (op != '*' && op != '/' && op != '%')
            break;
        curseur++;
        droite = parserFacteur();
        if (erreurExpression)
            break;

        if (op == '*')
            valeur = verifierLimites(valeur * droite);
        else if (droite == 0)
            return echec(op == '/' ? "division par zero." : "modulo par zero.");
        else if (op == '/')
            valeur = verifierLimites(valeur / droite);
        else
            valeur %= droite;
    }
    return valeur;
}

static long long parserExpression(void)
{
    long long valeur = parserTerme();

    while (!erreurExpression) {
        long long droite;
        char op;

        ignorerEspaces();
        op = *curseur;
        if (op != '+' && op != '-')
            break;
        curseur++;
        droite = parserTerme();
        if (erreurExpression)
            break;
        valeur = verifierLimites(op == '+' ? valeur + droite : valeur - droite);
    }
    return valeur;
}

/* Renvoie 1 en cas de succes, 0 si une erreur a ete signalee. */
static int evaluerExpression(const char *expression, int *resultat)
{
    long long valeur;

    curseur = expression;
    erreurExpression = 0;
    valeur = parserExpression();

    if (!erreurExpression) {
        ignorerEspaces();
        if (*curseur != '\0')
            echec("caracteres inattendus dans l'expression.");
        else
            verifierLimites(valeur);
    }
    if (erreurExpression)
        return 0;
    *resultat = (int)valeur;
    return 1;
}

/* =====================================
   CONDITIONS
   ===================================== */

static int verifierCondition(const char *condition)
{
    const char *p = strpbrk(condition, "=!<>");
    char gauche[MAX_LENGTH];
    char op;
    int a, b, egal;
    size_t n;

    /* Operateur absent, ou '=' / '!' isole */
    if (p == NULL || ((*p == '=' || *p == '!') && p[1] != '=')) {
        erreur("condition invalide: '%s' (operateurs: == != > < >= <=).",
               condition);
        return 0;
    }
    op = *p;
    egal = (p[1] == '=');
    n = (size_t)(p - condition);
    memcpy(gauche, condition, n);
    gauche[n] = '\0';

    if (!evaluerExpression(gauche, &a) ||
        !evaluerExpression(p + (egal ? 2 : 1), &b))
        return 0;

    if (op == '=') return a == b;
    if (op == '!') return a != b;
    if (op == '>') return egal ? a >= b : a > b;
    return egal ? a <= b : a < b;
}

/* =====================================
   INSTRUCTIONS SIMPLES
   ===================================== */

static void executerSaisir(const char *nom)
{
    char saisie[64];
    char *texte, *fin;
    long long valeur;

    if (!nomVariableValide(nom)) {
        erreur("nom de variable invalide: '%s'.", nom);
        return;
    }
    printf("Entrer votre %s : ", nom);
    fflush(stdout);

    do {    /* comme scanf, on ignore les lignes vides */
        if (fgets(saisie, sizeof(saisie), stdin) == NULL) {
            printf("\n");
            erreur("fin de l'entree, aucune valeur saisie.");
            arretDemande = 1;
            return;
        }
        if (strchr(saisie, '\n') == NULL && !feof(stdin)) {
            int c;
            while ((c = getchar()) != '\n' && c != EOF) {
            }
            printf("\n");
            erreur("saisie trop longue.");
            return;
        }
        texte = trim(saisie);
    } while (*texte == '\0');

    errno = 0;
    valeur = strtoll(texte, &fin, 10);
    if (fin == texte || *fin != '\0') {
        printf("\n");
        erreur("veuillez entrer un nombre entier.");
    } else if (errno == ERANGE || valeur < INT_MIN || valeur > INT_MAX) {
        printf("\n");
        erreur("nombre hors limites (%d a %d).", INT_MIN, INT_MAX);
    } else {
        definirVariable(nom, (int)valeur);
    }
}

static void executerAfficher(const char *argument)
{
    size_t n = strlen(argument);
    int valeur;

    if (n == 0)
        erreur("'afficher' attend un texte ou une expression.");
    else if (argument[0] == '"') {
        if (n < 2 || argument[n - 1] != '"')
            erreur("guillemets manquants ou texte apres le guillemet.");
        else
            printf("%.*s\n", (int)(n - 2), argument + 1);
    } else if (evaluerExpression(argument, &valeur))
        printf("%d\n", valeur);
}

static void executerAffectation(char *ligne, char *egal)
{
    char *nom;
    int valeur;

    *egal = '\0';
    nom = trim(ligne);
    if (!nomVariableValide(nom))
        erreur("nom de variable invalide: '%s'.", nom);
    else if (evaluerExpression(trim(egal + 1), &valeur))
        definirVariable(nom, valeur);
}

static void executerInstruction(const char *ligne)
{
    char copie[MAX_LENGTH];
    char *egal;

    strcpy(copie, ligne);       /* meme taille que la source */

    if (motCle(copie, "saisir", "")) {
        executerSaisir(trim(copie + 6));
        return;
    }
    if (motCle(copie, "scanf", "")) {
        executerSaisir(trim(copie + 5));
        return;
    }
    if (motCle(copie, "afficher", "\"(")) {
        executerAfficher(trim(copie + 8));
        return;
    }

    egal = strchr(copie, '=');
    if (egal != NULL && egal[1] != '=' &&
        (egal == copie || strchr("!<>", egal[-1]) == NULL)) {
        executerAffectation(copie, egal);
        return;
    }
    erreur("instruction inconnue: %s", copie);
}

/* =====================================
   STRUCTURE DES BLOCS
   ===================================== */

/* Verifie tout le programme avant execution. Renvoie 1 s'il est correct. */
static int verifierStructure(void)
{
    struct {
        TypeLigne type;
        int ligne;
        int aSinon, aCase, aDefault;
    } pile[MAX_LINES];
    int sommet = 0;
    int i;

    for (i = 0; i < nombreLignes; i++) {
        const char *s = lignes[i];
        TypeLigne type = typeLigne(s);
        TypeLigne parent = sommet ? pile[sommet - 1].type : L_VIDE;
        char partie[MAX_LENGTH];

        ligneCourante = i;
        if (type == L_VIDE)
            continue;

        if (parent == L_SWITCH && !pile[sommet - 1].aCase &&
            !pile[sommet - 1].aDefault &&
            type != L_CASE && type != L_DEFAULT && type != L_FIN)
            erreur("instruction placee avant le premier 'case'.");

        switch (type) {
        case L_SI:
        case L_TANTQUE:
        case L_SWITCH:
            if (type == L_SI && !extraireCondition(s, 2, "alors", partie))
                erreur("syntaxe attendue: si <condition> alors");
            if (type == L_TANTQUE && !extraireCondition(s, 7, "faire", partie))
                erreur("syntaxe attendue: tantque <condition> faire");
            if (type == L_SWITCH && s[6] == '\0')
                erreur("syntaxe attendue: switch <expression>");
            pile[sommet].type = type;
            pile[sommet].ligne = i;
            pile[sommet].aSinon = pile[sommet].aCase = 0;
            pile[sommet].aDefault = 0;
            sommet++;
            break;
        case L_SINON:
            if (parent != L_SI || pile[sommet - 1].aSinon)
                erreur("'sinon' sans 'si' correspondant.");
            else
                pile[sommet - 1].aSinon = 1;
            break;
        case L_CASE:
            if (parent != L_SWITCH)
                erreur("'case' hors d'un switch.");
            else
                pile[sommet - 1].aCase = 1;
            if (!extraireCase(s, partie))
                erreur("syntaxe attendue: case <valeur>: (seul sur sa ligne)");
            break;
        case L_DEFAULT:
            if (parent != L_SWITCH)
                erreur("'default' hors d'un switch.");
            else if (pile[sommet - 1].aDefault)
                erreur("un seul 'default' est permis par switch.");
            else
                pile[sommet - 1].aDefault = 1;
            strcpy(partie, s + 7);
            if (strcmp(trim(partie), ":") != 0)
                erreur("syntaxe attendue: default: (seul sur sa ligne)");
            break;
        case L_FIN:
            if (sommet == 0)
                erreur("'fin' sans bloc ouvert.");
            else
                sommet--;
            break;
        default:
            break;
        }
    }

    while (sommet > 0) {
        sommet--;
        ligneCourante = pile[sommet].ligne;
        erreur("bloc sans 'fin': %s", lignes[ligneCourante]);
    }
    return nombreErreurs == 0;
}

/* Renvoie la ligne du "fin" du bloc ouvert a la ligne "debut". */
static int trouverFinBloc(int debut, int *positionSinon)
{
    int i, profondeur = 0;

    *positionSinon = -1;
    for (i = debut + 1; i < nombreLignes; i++) {
        TypeLigne type = typeLigne(lignes[i]);

        if (type == L_SI || type == L_TANTQUE || type == L_SWITCH)
            profondeur++;
        else if (type == L_FIN) {
            if (profondeur == 0)
                return i;
            profondeur--;
        } else if (type == L_SINON && profondeur == 0)
            *positionSinon = i;
    }
    return nombreLignes;    /* impossible apres verifierStructure */
}

/* Fin du contenu d'un case : prochain case/default de meme niveau. */
static int trouverFinCase(int debut, int fin)
{
    int i, profondeur = 0;

    for (i = debut; i < fin; i++) {
        TypeLigne type = typeLigne(lignes[i]);

        if (type == L_SI || type == L_TANTQUE || type == L_SWITCH)
            profondeur++;
        else if (type == L_FIN)
            profondeur--;
        else if (profondeur == 0 && (type == L_CASE || type == L_DEFAULT))
            return i;
    }
    return fin;
}

/* =====================================
   EXECUTION
   ===================================== */

static void executerBloc(int debut, int fin);

/* Execute le premier case egal a la valeur, sinon default. Pas de "break". */
static void executerSwitch(int debut, int positionFin)
{
    char expression[MAX_LENGTH];
    int valeur, valeurCase;
    int defaut = -1;
    int i, suivant;

    strcpy(expression, lignes[debut] + 6);
    if (!evaluerExpression(trim(expression), &valeur))
        return;

    for (i = trouverFinCase(debut + 1, positionFin); i < positionFin;
         i = suivant) {
        suivant = trouverFinCase(i + 1, positionFin);

        if (typeLigne(lignes[i]) == L_DEFAULT) {
            defaut = i;
            continue;
        }
        ligneCourante = i;
        extraireCase(lignes[i], expression);
        if (!evaluerExpression(expression, &valeurCase))
            return;
        if (valeurCase == valeur) {
            executerBloc(i + 1, suivant);
            return;
        }
    }

    if (defaut != -1)
        executerBloc(defaut + 1, trouverFinCase(defaut + 1, positionFin));
}

static void executerTantque(int debut, int positionFin)
{
    char condition[MAX_LENGTH];
    int compteur = 0;

    extraireCondition(lignes[debut], 7, "faire", condition);

    for (;;) {
        int erreursAvant = nombreErreurs;

        ligneCourante = debut;
        if (arretDemande || !verifierCondition(condition))
            break;
        if (compteur >= MAX_LOOP) {
            erreur("limite de boucle atteinte (%d iterations).", MAX_LOOP);
            break;
        }
        if (totalIterations >= MAX_TOTAL_LOOP) {
            erreur("limite totale d'iterations atteinte, arret du programme.");
            arretDemande = 1;
            break;
        }
        compteur++;
        totalIterations++;
        executerBloc(debut + 1, positionFin);

        /* Evite de repeter la meme erreur des milliers de fois. */
        if (nombreErreurs != erreursAvant) {
            ligneCourante = debut;
            erreur("boucle interrompue a cause d'une erreur.");
            break;
        }
    }
}

static void executerBloc(int debut, int fin)
{
    int i = debut;

    while (i < fin && !arretDemande) {
        TypeLigne type = typeLigne(lignes[i]);
        int positionSinon, positionFin;

        ligneCourante = i;

        if (type == L_VIDE) {
            i++;
            continue;
        }
        if (type == L_SIMPLE) {
            executerInstruction(lignes[i]);
            i++;
            continue;
        }

        positionFin = trouverFinBloc(i, &positionSinon);

        if (type == L_SWITCH) {
            executerSwitch(i, positionFin);
        } else if (type == L_TANTQUE) {
            executerTantque(i, positionFin);
        } else if (type == L_SI) {
            char condition[MAX_LENGTH];
            int erreursAvant = nombreErreurs;
            int vrai;

            extraireCondition(lignes[i], 2, "alors", condition);
            vrai = verifierCondition(condition);
            /* Condition en erreur : aucune des deux branches. */
            if (nombreErreurs == erreursAvant) {
                if (vrai)
                    executerBloc(i + 1,
                                 positionSinon < 0 ? positionFin
                                                   : positionSinon);
                else if (positionSinon >= 0)
                    executerBloc(positionSinon + 1, positionFin);
            }
        }
        i = positionFin + 1;
    }
}

/* =====================================
   CHARGEMENT
   ===================================== */

/* Remplace les espaces insecables UTF-8 (hors texte) par des espaces. */
static void normaliser(char *s)
{
    char *source = s, *cible = s;
    int dansTexte = 0;

    while (*source != '\0') {
        if (*source == '"')
            dansTexte = !dansTexte;
        if (!dansTexte && (unsigned char)source[0] == 0xC2 &&
            (unsigned char)source[1] == 0xA0) {
            *cible++ = ' ';
            source += 2;
        } else
            *cible++ = *source++;
    }
    *cible = '\0';
}

static int chargerProgramme(const char *chemin)
{
    FILE *fichier = fopen(chemin, "rb");
    char tampon[MAX_LENGTH + 8];    /* marge : BOM, CR, LF */
    int ok = 1;

    if (fichier == NULL) {
        printf("Erreur: impossible d'ouvrir %s\n", chemin);
        return 0;
    }

    while (ok && fgets(tampon, sizeof(tampon), fichier) != NULL) {
        char *debut = tampon, *propre;
        int complete = strchr(tampon, '\n') != NULL || feof(fichier);

        ligneCourante = nombreLignes;
        if (nombreLignes == 0) {
            if (strncmp(debut, "\xEF\xBB\xBF", 3) == 0)
                debut += 3;                     /* BOM UTF-8 */
            else if (strncmp(debut, "\xFF\xFE", 2) == 0 ||
                     strncmp(debut, "\xFE\xFF", 2) == 0) {
                erreur("fichier en UTF-16, enregistrez-le en UTF-8.");
                ok = 0;
                break;
            }
        }
        debut[strcspn(debut, "\r\n")] = '\0';

        if (!complete || strlen(debut) >= MAX_LENGTH) {
            erreur("ligne trop longue (maximum %d octets).", MAX_LENGTH - 1);
            ok = 0;
        } else if (nombreLignes >= MAX_LINES) {
            printf("Erreur: programme trop long (maximum %d lignes).\n",
                   MAX_LINES);
            nombreErreurs++;
            ok = 0;
        } else {
            normaliser(debut);
            propre = trim(debut);
            strcpy(lignes[nombreLignes++], propre);
        }
    }
    if (ferror(fichier)) {
        printf("Erreur: lecture de %s impossible.\n", chemin);
        ok = 0;
    }
    fclose(fichier);
    return ok;
}

int main(int argc, char **argv)
{
    const char *chemin = argc > 1 ? argv[1] : "programme.txt";

#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);    /* accents dans les textes affiches */
#endif

    if (!chargerProgramme(chemin))
        return 1;

    printf("===== EXECUTION MINILANG 2.0 =====\n\n");
    if (verifierStructure())
        executerBloc(0, nombreLignes);
    else
        printf("Programme non execute: corrigez les erreurs ci-dessus.\n");
    printf("\n===== FIN DU PROGRAMME =====\n");

    return nombreErreurs == 0 ? 0 : 1;
}
