# Roadmap projet — Mes trajets sur UNA

**Objectif.** En levant le poignet, savoir quelle ligne prendre, à quel arrêt et dans combien de temps partir. Deux usages : consulter une ligne favorite ou rejoindre le domicile ou le travail depuis sa position. Le Havre sert de terrain d’essai, avec la même application pour les autres réseaux couverts.

## 1. Prouver la liaison iPhone → montre

- En parallèle, demander une clé Transit, vérifier les droits et quotas, et compiler une vue UNA lisant un petit fichier horodaté.
- Depuis un compagnon iOS minimal, envoyer deux départs fictifs en Bluetooth. Puis tester un départ réel de la C3, à l’arrêt et dans le sens choisis.
- Vérifier sur montre réelle la coexistence avec l’app UNA officielle, la reconnexion, puis le cas difficile : iPhone verrouillé depuis plusieurs heures, compagnon en arrière-plan, utilisateur toujours dans la même zone. Une entrée de zone ne peut pas servir de déclencheur dans ce dernier cas.
- Mesurer l’âge des données lorsqu’on ouvre la vue. Si l’actualisation exige de sortir l’iPhone, garder la synchronisation manuelle pour diagnostiquer et travailler le déclenchement avant d’élargir le projet.
- Sans montre, avancer sur le simulateur et garder explicitement ouverte la validation Bluetooth sur matériel.

## 2. Livrer la ligne favorite

- Sur iPhone, choisir le réseau, la ligne, l’arrêt et le sens pour chaque trajet. Enregistrer la marche jusqu’à chaque arrêt et une marge réglable. Les favoris sont propres au compagnon.
- Au poignet, afficher les deux prochains départs, leur source (prévision ou horaire théorique) et l’âge des données. Recalculer le compte à rebours localement.
- Calcul : heure du passage moins marche et marge. Si le départ est devenu inatteignable, proposer le suivant. Si le cache est périmé, masquer la consigne de départ. Prévoir le dernier bus, l’absence de service et la perte de connexion.
- Critère : en un regard, choisir entre partir maintenant, attendre ou vérifier un horaire devenu ancien. Tester l’aller et le retour sur la C3 entre Palais de Justice et Amiral Mouchez.

## 3. Automatiser domicile et travail

- Configurer deux zones sur l’iPhone. À domicile, proposer le trajet aller ; au travail, proposer le retour. Permettre d’inverser le choix sur la montre.
- Ailleurs, présenter « Rentrer », « Aller au travail » et l’accès à la ligne favorite. Si la localisation manque ou est ambiguë, offrir le choix manuel. Le calcul d’un itinéraire inédit arrive au jalon 4.
- Pilote proposé sur dix trajets, cinq dans chaque sens : relever le sens affiché, l’âge de la prévision, les ouvertures imposées du téléphone et les appels API. Cible initiale proposée : sur au moins neuf trajets sur dix, bon sens et donnée de moins de deux minutes sans ouvrir le compagnon. Ajuster ce seuil selon la cadence constatée du réseau. Une donnée périmée doit toujours être signalée.
- Version personnelle utilisable lorsque ce pilote passe.

## 4. Ajouter le trajet depuis n’importe où

- Confirmer l’accès au calcul d’itinéraires Transit avec la clé du projet.
- Depuis la position courante, choisir domicile ou travail. Afficher la marche initiale, le premier embarquement, la prochaine correspondance si nécessaire et l’arrivée prévue. Le détail peut s’ouvrir dans Transit sur iPhone.
- Valider trois scénarios : trajet direct, trajet avec correspondance, aucune desserte disponible. Si l’accès API au routage manque, proposer l’ouverture dans Transit et conserver le calcul au poignet comme fonctionnalité en attente.

## 5. Rendre l’application distribuable

- Faire configurer une ligne par un autre utilisateur dans une seconde agglomération, sans changer le code. Inclure un réseau ou un trajet dont les départs sont uniquement théoriques.
- Mesurer les appels par utilisateur, la consommation de batterie et la récupération après coupure Bluetooth. Examiner les quotas, les conditions d’affichage et la gestion de la clé pour la diffusion publique.
- Conserver les préférences sur l’iPhone ; envoyer à la montre seulement la synthèse nécessaire. Décider d’un éventuel service intermédiaire selon les conditions de Transit et le volume observé.
- Publier une bêta lorsque la configuration est reproductible, le comportement hors connexion explicite et l’accès fournisseur adapté.

## Dépendances et références

La consultation des départs et le routage sont proposés par Transit. L’accès effectif, la couverture et le quota de la clé se vérifient en situation. Le protocole de transfert de fichiers UNA est documenté. La fraîcheur de bout en bout avec iOS en arrière-plan reste une question expérimentale.

- [Transit — API, accès et liens vers l’application](https://transitapp.com/partners/apis)
- [Transit — documentation API](https://api-doc.transitapp.com/)
- [UNA — transfert de fichiers Bluetooth](https://www.developers.unawatch.com/latest/BLE-File-Transfer-Service.html)
- [UNA — SDK et simulateur](https://github.com/UNAWatch/una-sdk)
- [Apple — Bluetooth en arrière-plan](https://developer.apple.com/library/archive/documentation/NetworkingInternetWeb/Conceptual/CoreBluetooth_concepts/CoreBluetoothBackgroundProcessingForIOSApps/PerformingTasksWhileYourAppIsInTheBackground.html)
