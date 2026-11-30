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
  if (totalFrames == 0)
    return;
  dataPos = 0;
  applyData(frameData[curFrame], root);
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
      fscanf(arq, "%s", palavra);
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

  printf("Frames: %d  Canais: %d  millis: %d\n", totalFrames, totalChannels, millis);

  curFrame = 0;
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
