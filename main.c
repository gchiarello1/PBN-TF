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

#define PASSOS 4
char slowMotion = 0;
int subFrame = 0;
Node **joints = NULL;
int numJoints = 0;
int sel = 0;
Node *congelado = NULL;  

extern const char *RotNames[];

extern const int RotOrders[];

// Funcoes para liberacao de memoria da hierarquia
void freeTree();
void freeNode(Node *node);

// Funcao externa para inicializacao da OpenGL
void init();

// Funcao para ler o arquivo BVH
void lerArquivo(char *nomeArq);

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

// Pos. da aplicacao dos dados
int dataPos;

// Sobe pelos pais ate a raiz: se encontrar o nodo congelado,
// este nodo esta dentro da sub-arvore congelada
int estaCongelado(Node *n)
{
  for (Node *p = n; p != NULL; p = p->parent)
    if (p == congelado)
      return 1;
  return 0;
}

int contaJoints(Node *n)
{
  if (n->channels == 0)
    return 0;
  int total = 1;
  for (Node *f = n->children; f != NULL; f = f->next)
    total += contaJoints(f);
  return total;
}

int posJoint;
void preencheJoints(Node *n)
{
  if (n->channels == 0)
    return;
  joints[posJoint++] = n;
  for (Node *f = n->children; f != NULL; f = f->next)
    preencheJoints(f);
}

void mudaSelecao(int delta)
{
  if (numJoints == 0)
    return;
  sel = (sel + delta + numJoints) % numJoints;
  printf("Selecionado: %s\n", joints[sel]->name);
}

void alternaCongelamento()
{
  if (numJoints == 0)
    return;
  if (congelado == joints[sel])
    congelado = NULL;          // ja estava congelado: solta
  else
    congelado = joints[sel];   // congela (ou troca para o novo nodo)
  apply();
}

void textoCongelamento(char *buf)
{
  if (numJoints == 0)
    buf[0] = '\0';
  else
    sprintf(buf, "Nodo: %s %s", joints[sel]->name,
            congelado == joints[sel] ? "[CONGELADO]" : "");
}

void applyData(float data[], Node *n)
{
  if (n->numChildren == 0)
    return;
  int travado = estaCongelado(n);
  for (int c = 0; c < n->channels; c++)
  {
    if (!travado)
      n->channelData[c] = data[dataPos];
    dataPos++;
  }
  Node *ptr = n->children;
  while (ptr != NULL)
  {
    applyData(data, ptr);
    ptr = ptr->next;
  }
}

float difAngulo(float a, float b)
{
  float dif = fmodf(b - a + 180.0f, 360.0f);
  if (dif < 0)
    dif += 360.0f;
  return dif - 180.0f;
}

void applyDataMisturado(float a[], float b[], float t, Node *n)
{
  if (n->numChildren == 0)
    return;
  int travado = estaCongelado(n);
  for (int c = 0; c < n->channels; c++)
  {
    float va = a[dataPos];
    float vb = b[dataPos];
    dataPos++;
    if (travado)
      continue;

    if (n->channels == 6 && c < 3)
      n->channelData[c] = va + (vb - va) * t;
    else
      n->channelData[c] = va + difAngulo(va, vb) * t;
  }
  Node *ptr = n->children;
  while (ptr != NULL)
  {
    applyDataMisturado(a, b, t, ptr);
    ptr = ptr->next;
  }
}

void apply()
{
  if (totalFrames == 0)
    return;
  dataPos = 0;

  int temProximo = curFrame + 1 < totalFrames;

  if (slowMotion && subFrame > 0 && temProximo)
  {
    float t = (float)subFrame / PASSOS; // 0.25, 0.5, 0.75
    applyDataMisturado(frameData[curFrame], frameData[curFrame + 1], t, root);
  }
  else
  {
    applyData(frameData[curFrame], root);
  }
}

void lerArquivo(char *nomeArq)
{
  FILE *arq = fopen(nomeArq, "r");
  if (arq == NULL)
  {
    printf("Erro ao abrir o arquivo %s\n", nomeArq);
    exit(1);
  }

  char palavra[100];
  Node *atual = NULL;

  fscanf(arq, "%s", palavra);

  while (fscanf(arq, "%s", palavra) == 1)
  {
    if (strcmp(palavra, "ROOT") == 0 || strcmp(palavra, "JOINT") == 0)
    {
      char nome[50];
      float x, y, z;
      int canais;

      fscanf(arq, "%s", nome);
      fscanf(arq, "%s", palavra);
      fscanf(arq, "%s", palavra);
      fscanf(arq, "%f %f %f", &x, &y, &z);
      fscanf(arq, "%s", palavra); // CHANNELS
      fscanf(arq, "%d", &canais);

      char ordem[4];
      int k = 0;
      for (int i = 0; i < canais; i++)
      {
        fscanf(arq, "%s", palavra);
        if (strstr(palavra, "rotation") != NULL && k < 3)
        {
          ordem[k] = palavra[0];
          k++;
        }
      }
      ordem[k] = '\0';

      char rotOrder = XYZ;
      for (int i = 0; i < 6; i++)
      {
        if (strcmp(ordem, RotNames[i]) == 0)
          rotOrder = RotOrders[i];
      }

      atual = createNode(nome, atual, canais, rotOrder, x, y, z);
      if (root == NULL)
        root = atual;
    }
    else if (strcmp(palavra, "End") == 0)
    {
      float x, y, z;
      fscanf(arq, "%s", palavra);
      fscanf(arq, "%s", palavra);
      fscanf(arq, "%s", palavra);
      fscanf(arq, "%f %f %f", &x, &y, &z);
      atual = createNode("End", atual, 0, XYZ, x, y, z);
    }
    else if (strcmp(palavra, "}") == 0)
    {
      atual = atual->parent;
    }
    else if (strcmp(palavra, "MOTION") == 0)
    {
      break;
    }
  }

  float frameTime;
  fscanf(arq, "%s", palavra);
  fscanf(arq, "%d", &totalFrames);
  fscanf(arq, "%s", palavra);
  fscanf(arq, "%s", palavra);
  fscanf(arq, "%f", &frameTime);

  millis = frameTime * 1000;

  frameData = malloc(totalFrames * sizeof(float *));
  for (int f = 0; f < totalFrames; f++)
  {
    frameData[f] = malloc(totalChannels * sizeof(float));
    for (int c = 0; c < totalChannels; c++)
    {
      fscanf(arq, "%f", &frameData[f][c]);
    }
  }

  fclose(arq);
  numJoints = contaJoints(root);
  joints = malloc(numJoints * sizeof(Node *));
  posJoint = 0;
  preencheJoints(root);

  for (int i = 0; i < numJoints; i++)
    if (strstr(joints[i]->name, "Shoulder") != NULL)
    {
      sel = i;
      break;
    }

  printf("Frames: %d  Canais: %d  millis: %d\n", totalFrames, totalChannels, millis);

  curFrame = 0;
  apply();
}

void freeTree()
{
  Node *arvore = root;
  float **dados = frameData;
  root = NULL;
  frameData = NULL;

  freeNode(arvore);
  if (dados != NULL)
  {
    for (int f = 0; f < totalFrames; f++)
      free(dados[f]);
    free(dados);
  }
  free(joints);
  joints = NULL;
  numJoints = 0;
  congelado = NULL;
}

void freeNode(Node *node)
{
  if (node == NULL)
    return;
    
  while (node->children != NULL)
  {
    Node *filho = node->children;
    node->children = filho->next;
    node->numChildren--;
    freeNode(filho);
  }
  free(node->channelData);
  free(node); // por ultimo, o proprio nodo
}

void timer(int value) {
  if(totalFrames == 0)
    return;
  
  if(playing) {
    int passos = curFrame * PASSOS + subFrame;
    passos += slowMotion ? 1 : PASSOS;
    curFrame = passos / PASSOS;
    subFrame = passos % PASSOS;
    if (curFrame >= totalFrames)
    {
      curFrame = 0;
      subFrame = 0;
    }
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

  // Le o arquivo passado na linha de comando
  // (se nao passar nada, abre o capoeira.bvh)
  if (argc > 1)
    lerArquivo(argv[1]);
  else
    lerArquivo("capoeira.bvh");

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

  glutTimerFunc(millis, timer, 0);

  // inicia o tratamento dos eventos
  glutMainLoop();
}