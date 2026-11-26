// **********************************************************************
//	BVHViewer.c
//  Desenha e anima um esqueleto a partir de um arquivo BVH (BioVision)
//  Marcelo Cohen
//  marcelo.cohen@pucrs.br
// **********************************************************************

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "opengl.h"

// Raiz da hierarquia
Node *root;

// Total de frames
int totalFrames;

// Total de canais
int totalChannels;

// Frame atual
int curFrame = 0;

// Dados dos frames
float **frameData;

char playing = 0;

int millis = 33;

extern const char *RotNames[];

extern const int RotOrders[];

// Funcoes para liberacao de memoria da hierarquia
void freeTree();
void freeNode(Node *node);

// Funcao externa para inicializacao da OpenGL
void init();

// Funcao de teste para criar um esqueleto inicial
void initMaleSkel();

// Funcoes para criacao de nodos e aplicacao dos valores de um frame
Node *createNode(char *name, Node *parent, int numChannels, char rotOrder, float ofx,
                 float ofy, float ofz);
void applyData(float data[], Node *n);
void apply();

// **********************************************************************
//  Cria um nodo novo para a hierarquia, fazendo também a ligacao com
//  o seu pai (se houver)
//  Parametros:
//  - name: string com o nome do nodo
//  - parent: ponteiro para o nodo pai (NULL se for a raiz)
//  - numChannels: quantidade de canais de transformacao (3 ou 6)
//  - rotOrder: ordem de rotacao (XYZ, XZY, YXZ, YZX, ZXY, ZYX)
//  - ofx, ofy, ofz: offset (deslocamento) lido do arquivo
// **********************************************************************
Node *createNode(char *name, Node *parent, int numChannels, char rotOrder, float ofx,
                 float ofy, float ofz)
{
  Node *aux = malloc(sizeof(Node));
  aux->channels = numChannels;
  aux->channelData = calloc(sizeof(float), numChannels);
  strcpy(aux->name, name);
  aux->offset[0] = ofx;
  aux->offset[1] = ofy;
  aux->offset[2] = ofz;
  aux->rotOrder = rotOrder;
  aux->numChildren = 0;
  aux->children = NULL;
  aux->parent = parent;
  aux->next = NULL;
  if (parent)
  {
    if (parent->children == NULL)
    {
      // printf("First child: %s\n", aux->name);
      parent->children = aux;
    }
    else
    {
      Node *ptr = parent->children;
      while (ptr->next != NULL)
        ptr = ptr->next;
      // printf("Next child: %s\n", aux->name);
      ptr->next = aux;
    }
    parent->numChildren++;
  }
  printf("Created %s (%f %f %f) %d ", name, aux->offset[0], aux->offset[1], aux->offset[2],
         aux->rotOrder);
  if (aux->parent)
    printf(" with parent %s", aux->parent->name);
  printf("\n");
  totalChannels += numChannels;
  return aux;
}

//
// DADOS DE EXEMPLO DO PRIMEIRO FRAME (capoeira.bvh)
//

float data[] = {
    -71.964371, 92.268112, -5.516243, -4.116531, 19.410447, 21.319638,
    -0.000003, 10.181545, 0.131525, 9.263204, 19.239067, -14.858185,
    1.913602, -1.112504, -1.719491, 2.048845, -1.062812, -1.624536,
    0.000011, 16.740337, -2.049015, -1.099879, -9.398750, 0.914353,
    -0.000003, 9.617844, 1.684984, -6.383544, -25.818397, 3.024159,
    -0.000005, 22.037384, 7.501073, 0.000000, 0.000000, 0.000000,
    -4.569986, 11.014869, -2.160829, -0.671549, 0.260078, -0.278137,
    27.268624, -25.833794, -30.359207, 0.000044, 0.000009, 56.590764,
    -12.439922, -5.721757, 1.103724, -2.464813, -1.573965, 2.681906,
    -1.597841, -8.302662, 7.284760, -2.277593, 12.359022, -27.236102,
    -2.646282, -1.527796, 1.527811, -2.564254, -0.095667, -2.411959,
    -1.994571, -1.151568, 1.151570, -0.000002, 0.000000, -0.000004,
    -9.108313, -0.517876, 2.259804, -9.541954, -0.072300, 5.975246,
    53.210964, -2.807025, -5.600813, 28.197096, -0.829286, -3.301094,
    -0.000000, 0.000000, -0.000001, -9.532507, 0.000013, -0.000000,
    1.412537, 0.020677, 4.493992, 35.620222, -1.308042, -4.070095,
    20.057300, -1.172429, -2.399439, -0.000001, 0.000002, 0.000000,
    -9.103606, -0.043096, -1.865102, 14.689456, -0.204859, 2.957150,
    16.630524, -0.292165, -1.998787, 7.212145, -0.991468, -0.878507,
    0.000004, 0.000000, -0.000000, -8.076713, -0.486699, -3.806297,
    25.941342, -0.697003, -0.466640, 0.001470, 0.000000, -0.000176,
    -2.869903, -0.008767, 0.349597, 0.000002, 0.000000, -0.000001,
    4.570411, 11.014676, -2.160810, 10.347992, -0.003870, -3.023371,
    -20.415487, -30.757097, -27.781260, -0.000014, -0.000003, -78.673712,
    26.223518, 12.758763, -28.959217, 2.466105, -1.576202, 2.681697,
    10.101040, -0.479112, 5.564045, -0.097631, 2.872408, 4.467403,
    2.647889, -1.528745, 1.528752, 2.613265, -0.561293, 1.550175,
    1.998925, -1.154086, 1.154087, -0.000000, -0.000001, -0.000001,
    9.109303, -0.518015, 2.259899, 26.623799, -0.664890, -11.239353,
    -54.694434, -2.924934, 5.651980, -31.950706, -1.048617, 3.661598,
    0.000002, -0.000000, 0.000000, 9.533409, 0.000028, -0.000003,
    14.010053, -0.154808, -8.814856, -35.713191, -1.301899, 4.039554,
    -22.995375, -0.549804, 2.702227, -0.000000, -0.000001, 0.000000,
    9.104514, -0.042979, -1.865101, -0.632400, 0.040090, -6.173522,
    -16.222384, -0.275414, 1.932062, -8.861252, -0.082548, 1.065181,
    -0.000000, -0.000001, 0.000003, 8.077805, -0.486881, -3.806307,
    -11.914663, -0.147244, 2.816756, -0.489965, 0.016639, -4.056650,
    2.408013, -0.006098, -0.290527, -0.000000, 0.000000, 0.000000,
    -8.207795, -6.751705, -1.599535, -34.510801, -57.345401, -32.494109,
    9.049394, 46.608159, -4.429713, 3.074514, 5.612859, -6.459487,
    -0.000002, -11.462815, 0.000001, 0.000000, 0.000000, 0.000000,
    8.207808, -6.751703, -1.599542, -0.989597, -12.271604, 9.076135,
    12.545242, 51.372158, -13.944628, -11.991602, 3.377289, -4.430115,
    -0.000003, -16.531083, -0.000003, -0.000000, -0.000005, 0.000002
};

// Pos. da aplicacao dos dados
int dataPos;

void applyData(float data[], Node *n)
{
  // printf("%s:\n", n->name);
  if (n->numChildren == 0)
    return;
  for (int c = 0; c < n->channels; c++)
  {
    // printf("   %d -> %f\n", c, data[dataPos]);
    n->channelData[c] = data[dataPos++];
  }
  Node *ptr = n->children;
  while (ptr != NULL)
  {
    applyData(data, ptr);
    ptr = ptr->next;
  }
}

void apply()
{
  dataPos = 0;
  applyData(data, root);
}

void initMaleSkel()
{
  root = createNode("mixamorig:Hips", NULL, 6, ZXY, 0, 0, 0);
  Node *spine = createNode("mixamorig:Spine", root, 6, ZXY, 0, 10.1815, 0.131524);
  Node *spine1 = createNode("mixamorig:Spine1", spine, 3, ZXY, 0, 9.89399, -1.47071);
  Node *spine2 = createNode("mixamorig:Spine2", spine1, 3, ZXY, 0, 9.22079, -1.37064);
  Node *neck = createNode("mixamorig:Neck", spine2, 6, ZXY, 0, 16.7404, -2.04902);
  Node *head = createNode("mixamorig:Head", neck, 6, ZXY, 0, 9.61786, 1.68498);
  Node *headTop_End = createNode("mixamorig:HeadTop_End", head, 6, ZXY, 0, 22.0374, 7.50107);
  createNode("End", headTop_End, 0, XYZ, 0, 23.1066, -2.82825);
  Node *rightShoulder = createNode("mixamorig:RightShoulder", spine2, 6, ZXY, -4.57, 11.0149, -2.16084);
  Node *rightArm = createNode("mixamorig:RightArm", rightShoulder, 3, ZXY, -10.5929, -0.524796, -2.2321);
  Node *rightForeArm = createNode("mixamorig:RightForeArm", rightArm, 3, ZXY, -27.8415, 0, -2e-06);
  Node *rightHand = createNode("mixamorig:RightHand", rightForeArm, 3, ZXY, -28.3288, 0, -1e-06);
  Node *rightHandThumb1 = createNode("mixamorig:RightHandThumb1", rightHand, 6, ZXY, -2.4648, -1.57399, 2.68191);
  Node *rightHandThumb2 = createNode("mixamorig:RightHandThumb2", rightHandThumb1, 3, ZXY, -3.24478, -1.87338, 1.87338);
  Node *rightHandThumb3 = createNode("mixamorig:RightHandThumb3", rightHandThumb2, 6, ZXY, -2.64626, -1.52782, 1.52782);
  Node *rightHandThumb4 = createNode("mixamorig:RightHandThumb4", rightHandThumb3, 6, ZXY, -1.99459, -1.15158, 1.15158);
  createNode("End", rightHandThumb4, 0, XYZ, -1.86018, -1.14271, 1.36548);
  Node *rightHandIndex1 = createNode("mixamorig:RightHandIndex1", rightHand, 6, ZXY, -9.1083, -0.517883, 2.2598);
  Node *rightHandIndex2 = createNode("mixamorig:RightHandIndex2", rightHandIndex1, 3, ZXY, -3.7, 0, 0);
  Node *rightHandIndex3 = createNode("mixamorig:RightHandIndex3", rightHandIndex2, 3, ZXY, -2.85001, 0, 0);
  Node *rightHandIndex4 = createNode("mixamorig:RightHandIndex4", rightHandIndex3, 3, ZXY, -2.77219, 0, 0);
  createNode("End", rightHandIndex4, 0, XYZ, -2.7722, 0, -0.000484);
  Node *rightHandMiddle1 = createNode("mixamorig:RightHandMiddle1", rightHand, 6, ZXY, -9.5325, 0, -0);
  Node *rightHandMiddle2 = createNode("mixamorig:RightHandMiddle2", rightHandMiddle1, 3, ZXY, -3.7, 0, 0);
  Node *rightHandMiddle3 = createNode("mixamorig:RightHandMiddle3", rightHandMiddle2, 3, ZXY, -2.95, 0, 0);
  Node *rightHandMiddle4 = createNode("mixamorig:RightHandMiddle4", rightHandMiddle3, 3, ZXY, -2.94659, 0, 0);
  createNode("End", rightHandMiddle4, 0, XYZ, -2.9466, 0, -0.000982);
  Node *rightHandRing1 = createNode("mixamorig:RightHandRing1", rightHand, 6, ZXY, -9.1036, -0.043106, -1.8651);
  Node *rightHandRing2 = createNode("mixamorig:RightHandRing2", rightHandRing1, 3, ZXY, -3.3793, 0, 0);
  Node *rightHandRing3 = createNode("mixamorig:RightHandRing3", rightHandRing2, 3, ZXY, -2.88969, 0, 0);
  Node *rightHandRing4 = createNode("mixamorig:RightHandRing4", rightHandRing3, 3, ZXY, -2.6388, 0, 0);
  createNode("End", rightHandRing4, 0, XYZ, -2.6388, 0, 0.004218);
  Node *rightHandPinky1 = createNode("mixamorig:RightHandPinky1", rightHand, 6, ZXY, -8.0767, -0.486725, -3.8063);
  Node *rightHandPinky2 = createNode("mixamorig:RightHandPinky2", rightHandPinky1, 3, ZXY, -3.60001, 0, 0);
  Node *rightHandPinky3 = createNode("mixamorig:RightHandPinky3", rightHandPinky2, 3, ZXY, -2.1, 0, 0);
  Node *rightHandPinky4 = createNode("mixamorig:RightHandPinky4", rightHandPinky3, 3, ZXY, -2.11579, 0, 0);
  createNode("End", rightHandPinky4, 0, XYZ, -2.1158, 0, 0.000174);
  Node *leftShoulder = createNode("mixamorig:LeftShoulder", spine2, 6, ZXY, 4.5704, 11.0147, -2.16082);
  Node *leftArm = createNode("mixamorig:LeftArm", leftShoulder, 3, ZXY, 10.5924, -0.524597, -2.23212);
  Node *leftForeArm = createNode("mixamorig:LeftForeArm", leftArm, 3, ZXY, 27.8415, 0, 1e-06);
  Node *leftHand = createNode("mixamorig:LeftHand", leftForeArm, 3, ZXY, 28.3288, 0, -0);
  Node *leftHandThumb1 = createNode("mixamorig:LeftHandThumb1", leftHand, 6, ZXY, 2.4661, -1.5762, 2.6817);
  Node *leftHandThumb2 = createNode("mixamorig:LeftHandThumb2", leftHandThumb1, 3, ZXY, 3.24332, -1.87253, 1.87253);
  Node *leftHandThumb3 = createNode("mixamorig:LeftHandThumb3", leftHandThumb2, 6, ZXY, 2.64788, -1.52876, 1.52875);
  Node *leftHandThumb4 = createNode("mixamorig:LeftHandThumb4", leftHandThumb3, 6, ZXY, 1.99892, -1.15408, 1.15408);
  createNode("End", leftHandThumb4, 0, XYZ, 1.88404, -1.14915, 1.33765);
  Node *leftHandIndex1 = createNode("mixamorig:LeftHandIndex1", leftHand, 6, ZXY, 9.1093, -0.518005, 2.2599);
  Node *leftHandIndex2 = createNode("mixamorig:LeftHandIndex2", leftHandIndex1, 3, ZXY, 3.7, 0, 0);
  Node *leftHandIndex3 = createNode("mixamorig:LeftHandIndex3", leftHandIndex2, 3, ZXY, 2.85001, 0, 0);
  Node *leftHandIndex4 = createNode("mixamorig:LeftHandIndex4", leftHandIndex3, 3, ZXY, 2.77489, 0, 0);
  createNode("End", leftHandIndex4, 0, XYZ, 2.7749, 0, -7.2e-05);
  Node *leftHandMiddle1 = createNode("mixamorig:LeftHandMiddle1", leftHand, 6, ZXY, 9.5334, 0, 0);
  Node *leftHandMiddle2 = createNode("mixamorig:LeftHandMiddle2", leftHandMiddle1, 3, ZXY, 3.7, 0, 0);
  Node *leftHandMiddle3 = createNode("mixamorig:LeftHandMiddle3", leftHandMiddle2, 3, ZXY, 2.95, 0, 0);
  Node *leftHandMiddle4 = createNode("mixamorig:LeftHandMiddle4", leftHandMiddle3, 3, ZXY, 2.9529, 0, 0);
  createNode("End", leftHandMiddle4, 0, XYZ, 2.9529, 0, 0.000165);
  Node *leftHandRing1 = createNode("mixamorig:LeftHandRing1", leftHand, 6, ZXY, 9.1045, -0.042999, -1.8651);
  Node *leftHandRing2 = createNode("mixamorig:LeftHandRing2", leftHandRing1, 3, ZXY, 3.14999, 0, 0);
  Node *leftHandRing3 = createNode("mixamorig:LeftHandRing3", leftHandRing2, 3, ZXY, 2.95, 0, 0);
  Node *leftHandRing4 = createNode("mixamorig:LeftHandRing4", leftHandRing3, 3, ZXY, 2.6443, 0, 0);
  createNode("End", leftHandRing4, 0, XYZ, 2.6443, 0, 8.3e-05);
  Node *leftHandPinky1 = createNode("mixamorig:LeftHandPinky1", leftHand, 6, ZXY, 8.0778, -0.486893, -3.8063);
  Node *leftHandPinky2 = createNode("mixamorig:LeftHandPinky2", leftHandPinky1, 3, ZXY, 3.60001, 0, 0);
  Node *leftHandPinky3 = createNode("mixamorig:LeftHandPinky3", leftHandPinky2, 3, ZXY, 2.1, 0, 0);
  Node *leftHandPinky4 = createNode("mixamorig:LeftHandPinky4", leftHandPinky3, 3, ZXY, 2.1255, 0, 0);
  createNode("End", leftHandPinky4, 0, XYZ, 2.1255, 0, -0.001254);
  Node *rightUpLeg = createNode("mixamorig:RightUpLeg", root, 6, ZXY, -8.2078, -6.7517, -1.59954);
  Node *rightLeg = createNode("mixamorig:RightLeg", rightUpLeg, 3, ZXY, 4e-06, -44.3702, 0.345934);
  Node *rightFoot = createNode("mixamorig:RightFoot", rightLeg, 3, ZXY, 4e-06, -44.4237, -3.04353);
  Node *rightToeBase = createNode("mixamorig:RightToeBase", rightFoot, 3, ZXY, 1e-06, -8.72869, 10.7106);
  Node *rightToe_End = createNode("mixamorig:RightToe_End", rightToeBase, 3, ZXY, 0, -0.000665, 9.2781);
  createNode("End", rightToe_End, 0, XYZ, 0, -0.000665, 9.2781);
  Node *leftUpLeg = createNode("mixamorig:LeftUpLeg", root, 6, ZXY, 8.2078, -6.7517, -1.59954);
  Node *leftLeg = createNode("mixamorig:LeftLeg", leftUpLeg, 3, ZXY, 4e-06, -44.37, 0.34694);
  Node *leftFoot = createNode("mixamorig:LeftFoot", leftLeg, 3, ZXY, 4e-06, -44.4236, -3.04439);
  Node *leftToeBase = createNode("mixamorig:LeftToeBase", leftFoot, 3, ZXY, 1e-06, -8.72869, 10.7106);
  Node *leftToe_End = createNode("mixamorig:LeftToe_End", leftToeBase, 3, ZXY, 0, -0.00068, 9.2781);
  createNode("End", leftToe_End, 0, XYZ, 0, -0.00068, 9.2781);

  apply();
}

void freeTree()
{
  freeNode(root);
  if (frameData != NULL)
  {
    for (int f = 0; f < totalFrames; f++)
    {
      free(frameData[f]);
    }
    free(frameData);
  }
}

void freeNode(Node *node)
{
  // printf("Freeing %s %p\n", node->name,node->children);
  if (node == NULL)
    return;
  // printf("Freeing children...\n");
  Node *ptr = node->children;
  Node *aux;
  while (ptr != NULL)
  {
    aux = ptr->next;
    freeNode(ptr);
    ptr = aux;
  }
  // printf("Freeing channel data...\n");
  free(node->channelData);
}

void timer(int value) {
  if(totalFrames == 0)
    return;
  if(playing) {
    if (++curFrame >= totalFrames)
      curFrame = 0;
    apply();
    glutPostRedisplay();
  }
  glutTimerFunc(millis, timer, 0);
}

// **********************************************************************
//  Programa principal
// **********************************************************************
int main(int argc, char **argv)
{
  glutInit(&argc, argv);
  glutInitDisplayMode(GLUT_DOUBLE | GLUT_DEPTH | GLUT_RGB);
  glutInitWindowPosition(0, 0);

  // Define o tamanho inicial da janela grafica do programa
  glutInitWindowSize(650, 500);

  // Cria a janela na tela, definindo o nome da
  // que aparecera na barra de título da janela.
  glutCreateWindow("BVH Viewer");

  // executa algumas inicializações
  init();

  // Exemplo: monta manualmente um esqueleto
  // (no trabalho, deve-se ler do arquivo)
  initMaleSkel();

  // Define que o tratador de evento para
  // o redesenho da tela. A funcao "display"
  // será chamada automaticamente quando
  // for necessário redesenhar a janela
  glutDisplayFunc(display);

  // Define que a função que irá rodar a
  // continuamente. Esta função é usada para fazer animações
  // A funcao "display" será chamada automaticamente
  // sempre que for possível
  // glutIdleFunc ( display );

  // Define que o tratador de evento para
  // o redimensionamento da janela. A funcao "reshape"
  // será chamada automaticamente quando
  // o usuário alterar o tamanho da janela
  glutReshapeFunc(reshape);

  // Define que o tratador de evento para
  // as teclas. A funcao "keyboard"
  // será chamada automaticamente sempre
  // o usuário pressionar uma tecla comum
  glutKeyboardFunc(keyboard);

  // Define que o tratador de evento para
  // as teclas especiais(F1, F2,... ALT-A,
  // ALT-B, Teclas de Seta, ...).
  // A funcao "arrow_keys" será chamada
  // automaticamente sempre o usuário
  // pressionar uma tecla especial
  glutSpecialFunc(arrow_keys);

  // Registra a função callback para eventos de botões do mouse
  glutMouseFunc(mouse);

  // Registra a função callback para eventos de movimento do mouse
  glutMotionFunc(move);

  glutTimerFunc(33, timer, 0);

  // inicia o tratamento dos eventos
  glutMainLoop();
}
