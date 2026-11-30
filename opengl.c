#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "opengl.h"

// Raiz da hierarquia
extern Node *root;

// Total de frames
extern int totalFrames;

// Frame atual
extern int curFrame;

extern char playing;

extern char slowMotion;
extern int subFrame;

const char *RotNames[] = {"XYZ", "XZY", "YXZ", "YZX", "ZXY", "ZYX"};

const int RotOrders[] = {XYZ, XZY, YXZ, YZX, ZXY, ZYX};

#ifdef WIN32
typedef void (APIENTRY * PFNGLWINDOWPOS2IPROC) (GLint x, GLint y);
PFNGLWINDOWPOS2IPROC glWindowPos2i = NULL;
#endif

// Funcoes para liberacao de memoria da hierarquia
void freeTree();
void freeNode(Node *node);
void apply();
void mudaSelecao(int delta);
void alternaCongelamento();
void textoCongelamento(char *buf);

// Variaveis globais para manipulacao da visualizacao 3D
int width, height;
float deltax = 0, deltay = 0;
GLfloat angle = 60, fAspect = 1.0;
GLfloat rotX = 0, rotY = 0, rotX_ini = 0, rotY_ini = 0;
GLfloat ratio;
GLfloat angY, angX;
int x_ini = 0, y_ini = 0, bot = 0;
float Obs[3] = {0, 0, -500};
float Alvo[3];
float ObsIni[3];

// Alterna entre modelo 3D com skinning (1) e esqueleto cilindrico (0)
int useCharacterModel = 1;

// Partes anatomicas do modelo 3D do personagem
typedef enum {
  PART_HEAD = 0,
  PART_NECK,
  PART_CHEST,
  PART_CLAVICLE,
  PART_ABDOMEN,
  PART_PELVIS,
  PART_UPPER_ARM,
  PART_FOREARM,
  PART_HAND,
  PART_PALM,
  PART_FINGER,
  PART_THIGH,
  PART_CALF,
  PART_FOOT,
  PART_TOE,
  PART_COUNT
} BodyPart;

typedef enum {
  MTL_SKIN = 0,
  MTL_HAIR,
  MTL_EYES,
  MTL_LIPS,
  MTL_SHIRT,
  MTL_COLLAR,
  MTL_SHORTS,
  MTL_SHOES
} MaterialID;

typedef struct {
  int v[3];
  int n[3];
  int mtl;
} ObjTri;

typedef struct {
  int numV;
  int numN;
  int numF;
  float *V;    // 3 * numV
  float *N;    // 3 * numN
  ObjTri *F;   // numF
  float *curV; // 3 * numV (vertices deformados por Linear Blend Skinning)
  float *curN; // 3 * numN (normais deformadas por Linear Blend Skinning)
} ObjMesh;

static const char *partFilenames[PART_COUNT] = {
    "head.obj",      "neck.obj",    "chest.obj",   "clavicle.obj",
    "abdomen.obj",   "pelvis.obj",  "upper_arm.obj", "forearm.obj",
    "hand.obj",      "palm.obj",    "finger.obj",  "thigh.obj",
    "calf.obj",      "foot.obj",    "toe.obj"};

static ObjMesh partMeshes[PART_COUNT];

static int parseMaterialID(const char *mtl) {
  if (strcmp(mtl, "skin") == 0)
    return MTL_SKIN;
  if (strcmp(mtl, "hair") == 0)
    return MTL_HAIR;
  if (strcmp(mtl, "eyes") == 0)
    return MTL_EYES;
  if (strcmp(mtl, "lips") == 0)
    return MTL_LIPS;
  if (strcmp(mtl, "shirt") == 0)
    return MTL_SHIRT;
  if (strcmp(mtl, "collar") == 0)
    return MTL_COLLAR;
  if (strcmp(mtl, "shorts") == 0)
    return MTL_SHORTS;
  if (strcmp(mtl, "shoes") == 0)
    return MTL_SHOES;
  return MTL_SKIN;
}

static void applyMaterialByID(int mtl) {
  switch (mtl) {
  case MTL_SKIN:
    glColor3f(0.88f, 0.67f, 0.53f);
    break;
  case MTL_HAIR:
    glColor3f(0.16f, 0.11f, 0.08f);
    break;
  case MTL_EYES:
    glColor3f(0.12f, 0.14f, 0.18f);
    break;
  case MTL_LIPS:
    glColor3f(0.75f, 0.46f, 0.42f);
    break;
  case MTL_SHIRT:
    glColor3f(0.15f, 0.38f, 0.68f);
    break;
  case MTL_COLLAR:
    glColor3f(0.92f, 0.93f, 0.95f);
    break;
  case MTL_SHORTS:
    glColor3f(0.18f, 0.20f, 0.26f);
    break;
  case MTL_SHOES:
    glColor3f(0.82f, 0.18f, 0.16f);
    break;
  default:
    glColor3f(0.80f, 0.80f, 0.80f);
    break;
  }
}

// Carrega malha Wavefront .obj em memoria para deformacao por skinning
static void loadObjMesh(const char *filename, ObjMesh *mesh) {
  memset(mesh, 0, sizeof(ObjMesh));
  char path[256];
  FILE *fp = NULL;
  const char *prefixes[] = {"models/", "../models/",
                            "bvhviewer-base-complete/models/",
                            "bvhviewer-base/models/"};
  for (int i = 0; i < 4; i++) {
    snprintf(path, sizeof(path), "%s%s", prefixes[i], filename);
    fp = fopen(path, "r");
    if (fp)
      break;
  }
  if (!fp)
    return;

  int maxV = 1024, maxN = 1024, maxF = 2048;
  mesh->V = (float *)malloc(sizeof(float) * 3 * maxV);
  mesh->N = (float *)malloc(sizeof(float) * 3 * maxN);
  mesh->F = (ObjTri *)malloc(sizeof(ObjTri) * maxF);

  int curMtl = MTL_SKIN;
  char line[256];
  while (fgets(line, sizeof(line), fp)) {
    if (strncmp(line, "v ", 2) == 0) {
      if (mesh->numV >= maxV) {
        maxV *= 2;
        mesh->V = (float *)realloc(mesh->V, sizeof(float) * 3 * maxV);
      }
      sscanf(line + 2, "%f %f %f", &mesh->V[3 * mesh->numV],
             &mesh->V[3 * mesh->numV + 1], &mesh->V[3 * mesh->numV + 2]);
      mesh->numV++;
    } else if (strncmp(line, "vn ", 3) == 0) {
      if (mesh->numN >= maxN) {
        maxN *= 2;
        mesh->N = (float *)realloc(mesh->N, sizeof(float) * 3 * maxN);
      }
      sscanf(line + 3, "%f %f %f", &mesh->N[3 * mesh->numN],
             &mesh->N[3 * mesh->numN + 1], &mesh->N[3 * mesh->numN + 2]);
      mesh->numN++;
    } else if (strncmp(line, "usemtl ", 7) == 0) {
      char mtlName[64];
      if (sscanf(line + 7, "%63s", mtlName) == 1)
        curMtl = parseMaterialID(mtlName);
    } else if (strncmp(line, "f ", 2) == 0) {
      int vi[4] = {0}, ni[4] = {0};
      char *tok = strtok(line + 2, " \t\r\n");
      int k = 0;
      while (tok && k < 4) {
        if (strstr(tok, "//")) {
          sscanf(tok, "%d//%d", &vi[k], &ni[k]);
        } else if (strchr(tok, '/')) {
          int ti = 0;
          if (sscanf(tok, "%d/%d/%d", &vi[k], &ti, &ni[k]) < 3)
            sscanf(tok, "%d/%d", &vi[k], &ti);
        } else {
          sscanf(tok, "%d", &vi[k]);
        }
        k++;
        tok = strtok(NULL, " \t\r\n");
      }
      if (k >= 3) {
        if (mesh->numF + 2 >= maxF) {
          maxF *= 2;
          mesh->F = (ObjTri *)realloc(mesh->F, sizeof(ObjTri) * maxF);
        }
        ObjTri t;
        t.mtl = curMtl;
        for (int m = 0; m < 3; m++) {
          t.v[m] = vi[m] - 1;
          t.n[m] = ni[m] - 1;
        }
        mesh->F[mesh->numF++] = t;
      }
    }
  }
  fclose(fp);
  mesh->curV = (float *)malloc(sizeof(float) * 3 * (mesh->numV + 1));
  mesh->curN = (float *)malloc(sizeof(float) * 3 * (mesh->numN + 1));
}

void initCharacterModels() {
  for (int i = 0; i < PART_COUNT; i++) {
    loadObjMesh(partFilenames[i], &partMeshes[i]);
  }
}

// **********************************************************************
//  Estruturas e matematica de Linear Blend Skinning (LBS)
// **********************************************************************
#define MAX_SKIN_BONES 128

typedef struct {
  BodyPart part;
  float p0[3];
  float p1[3];
  float dir[3];
  float right[3];
  float front[3];
  float length;
  float rx, ry;
  int parentBone; // Indice do osso pai (-1 se nao houver)
  int childBone;  // Indice do osso filho (-1 se nao houver)
  float weldParentWeight; // Peso maximo no pai em z=0 (tipicamente 0.5)
  float weldChildWeight;  // Peso maximo no filho em z=1 (tipicamente 0.5)
} SkinnedBone;

static SkinnedBone skinBones[MAX_SKIN_BONES];
static int numSkinBones = 0;

static void vec3Sub(const float a[3], const float b[3], float out[3]) {
  out[0] = a[0] - b[0];
  out[1] = a[1] - b[1];
  out[2] = a[2] - b[2];
}

static float vec3Dot(const float a[3], const float b[3]) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void vec3Cross(const float a[3], const float b[3], float out[3]) {
  out[0] = a[1] * b[2] - a[2] * b[1];
  out[1] = a[2] * b[0] - a[0] * b[2];
  out[2] = a[0] * b[1] - a[1] * b[0];
}

static float vec3Normalize(float v[3]) {
  float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  if (l > 1e-6f) {
    v[0] /= l;
    v[1] /= l;
    v[2] /= l;
  }
  return l;
}

// Matrizes 4x4 column-major (padrao OpenGL)
static void mat4Identity(float m[16]) {
  memset(m, 0, sizeof(float) * 16);
  m[0] = m[5] = m[10] = m[15] = 1.0f;
}

static void mat4Mul(const float A[16], const float B[16], float out[16]) {
  float r[16];
  for (int col = 0; col < 4; col++) {
    for (int row = 0; row < 4; row++) {
      r[col * 4 + row] = A[0 * 4 + row] * B[col * 4 + 0] +
                         A[1 * 4 + row] * B[col * 4 + 1] +
                         A[2 * 4 + row] * B[col * 4 + 2] +
                         A[3 * 4 + row] * B[col * 4 + 3];
    }
  }
  memcpy(out, r, sizeof(float) * 16);
}

static void mat4Translate(float m[16], float tx, float ty, float tz) {
  float t[16];
  mat4Identity(t);
  t[12] = tx;
  t[13] = ty;
  t[14] = tz;
  mat4Mul(m, t, m);
}

static void mat4RotateAxis(float m[16], float deg, float x, float y, float z) {
  float rad = deg * (float)M_PI / 180.0f;
  float c = cosf(rad), s = sinf(rad);
  float r[16];
  mat4Identity(r);
  if (x > 0.5f) {
    r[5] = c;
    r[9] = -s;
    r[6] = s;
    r[10] = c;
  } else if (y > 0.5f) {
    r[0] = c;
    r[8] = s;
    r[2] = -s;
    r[10] = c;
  } else if (z > 0.5f) {
    r[0] = c;
    r[4] = -s;
    r[1] = s;
    r[5] = c;
  }
  mat4Mul(m, r, m);
}

static void mat4TransformPoint(const float m[16], const float p[3],
                               float out[3]) {
  out[0] = m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12];
  out[1] = m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13];
  out[2] = m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14];
}

// Transporte paralelo sem torcao (swing rotation) de um osso pai para o filho
static void transportFrame(const float rightP[3], const float dirP[3],
                           const float dirA[3], float rightA[3],
                           float frontA[3]) {
  float k[3];
  vec3Cross(dirP, dirA, k);
  float c = vec3Dot(dirP, dirA);

  if (c > -0.995f) {
    float kr[3], kkr[3];
    vec3Cross(k, rightP, kr);
    vec3Cross(k, kr, kkr);
    float inv = 1.0f / (1.0f + c);
    rightA[0] = rightP[0] + kr[0] + kkr[0] * inv;
    rightA[1] = rightP[1] + kr[1] + kkr[1] * inv;
    rightA[2] = rightP[2] + kr[2] + kkr[2] * inv;
  } else {
    rightA[0] = rightP[0];
    rightA[1] = rightP[1];
    rightA[2] = rightP[2];
  }

  float d = vec3Dot(rightA, dirA);
  rightA[0] -= d * dirA[0];
  rightA[1] -= d * dirA[1];
  rightA[2] -= d * dirA[2];
  if (vec3Normalize(rightA) < 1e-5f) {
    rightA[0] = 1.0f;
    rightA[1] = 0.0f;
    rightA[2] = 0.0f;
  }
  vec3Cross(dirA, rightA, frontA);
  vec3Normalize(frontA);
}

static void frameFromRightHint(const float dir[3], const float rightHint[3],
                               float right[3], float front[3]) {
  float d = vec3Dot(rightHint, dir);
  right[0] = rightHint[0] - d * dir[0];
  right[1] = rightHint[1] - d * dir[1];
  right[2] = rightHint[2] - d * dir[2];
  if (vec3Normalize(right) < 1e-5f) {
    right[0] = 1.0f;
    right[1] = 0.0f;
    right[2] = 0.0f;
  }
  vec3Cross(dir, right, front);
  vec3Normalize(front);
}

static void frameFromFrontHint(const float dir[3], const float frontHint[3],
                               float right[3], float front[3]) {
  vec3Cross(frontHint, dir, right);
  if (vec3Normalize(right) < 1e-5f) {
    float alt[3] = {0.0f, 0.0f, 1.0f};
    vec3Cross(alt, dir, right);
    vec3Normalize(right);
  }
  vec3Cross(dir, right, front);
  vec3Normalize(front);
}

static int addSkinnedBone(BodyPart part, const float p0[3], const float p1[3],
                          float rx, float ry, int parentIdx, float weldParentW,
                          float weldChildW, const float *rightHint,
                          const float *frontHint) {
  if (numSkinBones >= MAX_SKIN_BONES)
    return -1;
  float dir[3];
  vec3Sub(p1, p0, dir);
  float len = vec3Normalize(dir);
  if (len < 1e-4f)
    return -1;

  int idx = numSkinBones++;
  SkinnedBone *b = &skinBones[idx];
  b->part = part;
  memcpy(b->p0, p0, sizeof(float) * 3);
  memcpy(b->p1, p1, sizeof(float) * 3);
  memcpy(b->dir, dir, sizeof(float) * 3);
  b->length = len;
  b->rx = rx;
  b->ry = ry;
  b->parentBone = parentIdx;
  b->childBone = -1;
  b->weldParentWeight = weldParentW;
  b->weldChildWeight = weldChildW;

  if (rightHint) {
    frameFromRightHint(dir, rightHint, b->right, b->front);
  } else if (frontHint) {
    frameFromFrontHint(dir, frontHint, b->right, b->front);
  } else if (parentIdx >= 0) {
    transportFrame(skinBones[parentIdx].right, skinBones[parentIdx].dir, dir,
                   b->right, b->front);
  } else {
    float defFront[3] = {0.0f, 0.0f, 1.0f};
    frameFromFrontHint(dir, defFront, b->right, b->front);
  }

  // Garante consistencia de orientacao sem torcao de 180 graus com o pai
  if (parentIdx >= 0 && weldParentW > 0.0f) {
    float trRight[3], trFront[3];
    transportFrame(skinBones[parentIdx].right, skinBones[parentIdx].dir, dir,
                   trRight, trFront);
    if (vec3Dot(b->right, trRight) < 0.0f) {
      b->right[0] = -b->right[0];
      b->right[1] = -b->right[1];
      b->right[2] = -b->right[2];
      vec3Cross(dir, b->right, b->front);
      vec3Normalize(b->front);
    }
    skinBones[parentIdx].childBone = idx;
  }

  return idx;
}

static void computeNodeLocalMatrix(Node *node, float localMat[16]) {
  mat4Identity(localMat);
  int c = 0;
  if (node->channels == 6) {
    mat4Translate(localMat, node->channelData[0], node->channelData[1],
                  node->channelData[2]);
    c = 3;
  } else {
    mat4Translate(localMat, node->offset[0], node->offset[1], node->offset[2]);
  }
  if (node->channels >= 3) {
    switch (node->rotOrder) {
    case XYZ:
      mat4RotateAxis(localMat, node->channelData[c++], 1, 0, 0);
      mat4RotateAxis(localMat, node->channelData[c++], 0, 1, 0);
      mat4RotateAxis(localMat, node->channelData[c++], 0, 0, 1);
      break;
    case XZY:
      mat4RotateAxis(localMat, node->channelData[c++], 1, 0, 0);
      mat4RotateAxis(localMat, node->channelData[c++], 0, 0, 1);
      mat4RotateAxis(localMat, node->channelData[c++], 0, 1, 0);
      break;
    case YXZ:
      mat4RotateAxis(localMat, node->channelData[c++], 0, 1, 0);
      mat4RotateAxis(localMat, node->channelData[c++], 1, 0, 0);
      mat4RotateAxis(localMat, node->channelData[c++], 0, 0, 1);
      break;
    case YZX:
      mat4RotateAxis(localMat, node->channelData[c++], 0, 1, 0);
      mat4RotateAxis(localMat, node->channelData[c++], 0, 0, 1);
      mat4RotateAxis(localMat, node->channelData[c++], 1, 0, 0);
      break;
    case ZXY:
      mat4RotateAxis(localMat, node->channelData[c++], 0, 0, 1);
      mat4RotateAxis(localMat, node->channelData[c++], 1, 0, 0);
      mat4RotateAxis(localMat, node->channelData[c++], 0, 1, 0);
      break;
    case ZYX:
      mat4RotateAxis(localMat, node->channelData[c++], 0, 0, 1);
      mat4RotateAxis(localMat, node->channelData[c++], 0, 1, 0);
      mat4RotateAxis(localMat, node->channelData[c++], 1, 0, 0);
      break;
    }
  }
}

// Constroi recursivamente os ossos com skinning no espaco do mundo
static void buildCharacterSkinTree(Node *node, const float parentWorld[16],
                                   int parentBoneIdx) {
  if (!node)
    return;

  float worldMat[16];
  float localMat[16];
  computeNodeLocalMatrix(node, localMat);
  mat4Mul(parentWorld, localMat, worldMat);

  const char *name = node->name;

  // Ignora nodos folha / End Sites
  if (node->numChildren == 0 || strstr(name, "_End") != NULL ||
      strcmp(name, "End") == 0 || strcmp(name, "Top") == 0 ||
      strcmp(name, "EndLHand") == 0 || strcmp(name, "RLHand") == 0 ||
      strcmp(name, "LToe2") == 0 || strcmp(name, "RToe2") == 0) {
    return;
  }

  float p0[3] = {worldMat[12], worldMat[13], worldMat[14]};
  int myBoneIdx = parentBoneIdx;

  // 1. PELVIS / HIPS
  if (strstr(name, "Hips") != NULL || node->parent == NULL) {
    Node *spineChild = NULL, *leftLeg = NULL, *rightLeg = NULL;
    for (Node *c = node->children; c != NULL; c = c->next) {
      if (strstr(c->name, "Spine") != NULL)
        spineChild = c;
      else if (strstr(c->name, "LUpLeg") != NULL ||
               strstr(c->name, "LeftUpLeg") != NULL)
        leftLeg = c;
      else if (strstr(c->name, "RUpLeg") != NULL ||
               strstr(c->name, "RightUpLeg") != NULL)
        rightLeg = c;
    }
    if (spineChild && leftLeg && rightLeg) {
      float wL[3], wR[3], wS[3];
      mat4TransformPoint(worldMat, leftLeg->offset, wL);
      mat4TransformPoint(worldMat, rightLeg->offset, wR);
      mat4TransformPoint(worldMat, spineChild->offset, wS);

      float hipMid[3] = {0.5f * (wL[0] + wR[0]), 0.5f * (wL[1] + wR[1]),
                         0.5f * (wL[2] + wR[2])};
      float rightVec[3];
      vec3Sub(wR, wL, rightVec);

      int pelvisIdx = addSkinnedBone(PART_PELVIS, hipMid, wS, 13.0f, 9.5f, -1,
                                     0.0f, 0.5f, rightVec, NULL);

      for (Node *c = node->children; c != NULL; c = c->next) {
        if (c == spineChild)
          buildCharacterSkinTree(c, worldMat, pelvisIdx);
        else
          buildCharacterSkinTree(c, worldMat, -1);
      }
      return;
    }
  }

  // 2. TORAX SUPERIOR / CHEST
  if (strstr(name, "Spine") != NULL && node->numChildren > 1) {
    Node *neckChild = NULL, *leftSh = NULL, *rightSh = NULL;
    for (Node *c = node->children; c != NULL; c = c->next) {
      if (strstr(c->name, "Neck") != NULL)
        neckChild = c;
      else if (strstr(c->name, "LeftShoulder") != NULL ||
               strstr(c->name, "LShoulder") != NULL)
        leftSh = c;
      else if (strstr(c->name, "RightShoulder") != NULL ||
               strstr(c->name, "RShoulder") != NULL)
        rightSh = c;
    }
    if (neckChild && leftSh && rightSh) {
      float wNeck[3], wLSh[3], wRSh[3];
      mat4TransformPoint(worldMat, neckChild->offset, wNeck);
      mat4TransformPoint(worldMat, leftSh->offset, wLSh);
      mat4TransformPoint(worldMat, rightSh->offset, wRSh);

      float rightVec[3];
      vec3Sub(wRSh, wLSh, rightVec);

      int chestIdx =
          addSkinnedBone(PART_CHEST, p0, wNeck, 13.0f, 9.5f, parentBoneIdx,
                         0.5f, 0.5f, rightVec, NULL);

      // Pontes dos ombros soldadas aos bracos
      float shBaseLocal[3] = {0.68f * neckChild->offset[0],
                              0.68f * neckChild->offset[1],
                              0.68f * neckChild->offset[2]};
      float wShBase[3];
      mat4TransformPoint(worldMat, shBaseLocal, wShBase);

      float chestFront[3] = {0.0f, 0.0f, 1.0f};
      if (chestIdx >= 0)
        memcpy(chestFront, skinBones[chestIdx].front, sizeof(float) * 3);

      int lBridgeIdx =
          addSkinnedBone(PART_CLAVICLE, wShBase, wLSh, 4.8f, 4.8f, -1, 0.0f,
                         0.5f, NULL, chestFront);
      int rBridgeIdx =
          addSkinnedBone(PART_CLAVICLE, wShBase, wRSh, 4.8f, 4.8f, -1, 0.0f,
                         0.5f, NULL, chestFront);

      for (Node *c = node->children; c != NULL; c = c->next) {
        if (c == neckChild)
          buildCharacterSkinTree(c, worldMat, chestIdx);
        else if (c == leftSh)
          buildCharacterSkinTree(c, worldMat, lBridgeIdx);
        else if (c == rightSh)
          buildCharacterSkinTree(c, worldMat, rBridgeIdx);
        else
          buildCharacterSkinTree(c, worldMat, -1);
      }
      return;
    }
  }

  // 3. MAO COM MULTIPLOS DEDOS
  if (strstr(name, "Hand") != NULL && node->numChildren > 1) {
    Node *middle1 = NULL;
    for (Node *c = node->children; c != NULL; c = c->next) {
      if (strstr(c->name, "Middle1") != NULL)
        middle1 = c;
    }
    if (middle1) {
      float wMid[3];
      mat4TransformPoint(worldMat, middle1->offset, wMid);
      addSkinnedBone(PART_PALM, p0, wMid, 4.2f, 2.3f, parentBoneIdx, 0.5f,
                     0.0f, NULL, NULL);
      for (Node *c = node->children; c != NULL; c = c->next) {
        buildCharacterSkinTree(c, worldMat, -1);
      }
      return;
    }
  }

  // Nodos com 1 filho principal
  Node *child = node->children;
  if (!child)
    return;

  float p1[3];
  mat4TransformPoint(worldMat, child->offset, p1);
  float localLen = sqrtf(child->offset[0] * child->offset[0] +
                         child->offset[1] * child->offset[1] +
                         child->offset[2] * child->offset[2]);

  if (strstr(name, "Spine") != NULL) {
    myBoneIdx = addSkinnedBone(PART_ABDOMEN, p0, p1, 13.0f, 9.5f, parentBoneIdx,
                               0.5f, 0.5f, NULL, NULL);
  } else if (strstr(name, "Neck") != NULL) {
    myBoneIdx = addSkinnedBone(PART_NECK, p0, p1, 4.5f, 4.5f, parentBoneIdx,
                               0.5f, 0.5f, NULL, NULL);
  } else if (strstr(name, "Head") != NULL) {
    float adjLocal[3] = {child->offset[0], child->offset[1],
                         child->offset[2] * 0.25f};
    float adjL = sqrtf(adjLocal[0] * adjLocal[0] + adjLocal[1] * adjLocal[1] +
                       adjLocal[2] * adjLocal[2]);
    float targetH =
        (localLen > 20.0f) ? 19.5f : (localLen < 17.5f ? 18.5f : localLen);
    if (adjL > 0.1f) {
      adjLocal[0] *= (targetH / adjL);
      adjLocal[1] *= (targetH / adjL);
      adjLocal[2] *= (targetH / adjL);
    }
    mat4TransformPoint(worldMat, adjLocal, p1);
    float headFront[3] = {worldMat[8], worldMat[9], worldMat[10]};
    myBoneIdx = addSkinnedBone(PART_HEAD, p0, p1, 8.2f, 9.5f, parentBoneIdx,
                               0.5f, 0.0f, NULL, headFront);
  } else if (strstr(name, "Shoulder") != NULL) {
    myBoneIdx = addSkinnedBone(PART_CLAVICLE, p0, p1, 4.8f, 4.8f, parentBoneIdx,
                               0.5f, 0.5f, NULL, NULL);
  } else if (strstr(name, "ForeArm") != NULL) {
    myBoneIdx = addSkinnedBone(PART_FOREARM, p0, p1, 3.8f, 3.8f, parentBoneIdx,
                               0.5f, 0.5f, NULL, NULL);
  } else if (strstr(name, "Arm") != NULL) {
    myBoneIdx = addSkinnedBone(PART_UPPER_ARM, p0, p1, 4.8f, 4.8f,
                               parentBoneIdx, 0.5f, 0.5f, NULL, NULL);
  } else if (strstr(name, "Thumb") != NULL || strstr(name, "Index") != NULL ||
             strstr(name, "Middle") != NULL || strstr(name, "Ring") != NULL ||
             strstr(name, "Pinky") != NULL) {
    if (strstr(name, "4") == NULL) {
      float r = 0.28f * localLen;
      if (r < 0.55f)
        r = 0.55f;
      if (r > 0.90f)
        r = 0.90f;
      int isTip = (strstr(name, "3") != NULL);
      myBoneIdx = addSkinnedBone(PART_FINGER, p0, p1, r, r, parentBoneIdx,
                                 (parentBoneIdx >= 0 ? 0.4f : 0.0f),
                                 (isTip ? 0.0f : 0.4f), NULL, NULL);
    }
  } else if (strstr(name, "Hand") != NULL) {
    float handLocal[3] = {0.85f * child->offset[0], 0.85f * child->offset[1],
                          0.85f * child->offset[2]};
    mat4TransformPoint(worldMat, handLocal, p1);
    myBoneIdx = addSkinnedBone(PART_HAND, p0, p1, 4.2f, 2.3f, parentBoneIdx,
                               0.5f, 0.0f, NULL, NULL);
  } else if (strstr(name, "UpLeg") != NULL) {
    float kneeFront[3] = {worldMat[8], worldMat[9], worldMat[10]};
    myBoneIdx = addSkinnedBone(PART_THIGH, p0, p1, 7.4f, 7.4f, -1, 0.0f, 0.5f,
                               NULL, kneeFront);
  } else if (strstr(name, "Leg") != NULL) {
    float shinFront[3] = {worldMat[8], worldMat[9], worldMat[10]};
    myBoneIdx = addSkinnedBone(PART_CALF, p0, p1, 5.2f, 5.2f, parentBoneIdx,
                               0.5f, 0.0f, NULL, shinFront);
  } else if (strstr(name, "Foot") != NULL) {
    float instepUp[3] = {worldMat[4], worldMat[5], worldMat[6]};
    myBoneIdx = addSkinnedBone(PART_FOOT, p0, p1, 4.6f, 4.8f, -1, 0.0f, 0.5f,
                               NULL, instepUp);
  } else if (strstr(name, "Toe") != NULL) {
    float scaleZ = (localLen > 6.5f) ? (6.5f / localLen) : 1.0f;
    float toeLocal[3] = {scaleZ * child->offset[0], scaleZ * child->offset[1],
                         scaleZ * child->offset[2]};
    mat4TransformPoint(worldMat, toeLocal, p1);
    myBoneIdx = addSkinnedBone(PART_TOE, p0, p1, 4.5f, 4.4f, parentBoneIdx,
                               0.5f, 0.0f, NULL, NULL);
  }

  for (Node *c = node->children; c != NULL; c = c->next) {
    buildCharacterSkinTree(c, worldMat, myBoneIdx);
  }
}

// Deforma os vertices e normais via Linear Blend Skinning e desenha a malha
static void deformAndDrawSkinnedBone(int boneIdx) {
  const SkinnedBone *b = &skinBones[boneIdx];
  ObjMesh *mesh = &partMeshes[b->part];
  if (mesh->numV == 0 || mesh->numF == 0)
    return;

  const SkinnedBone *parent =
      (b->parentBone >= 0) ? &skinBones[b->parentBone] : NULL;
  const SkinnedBone *child =
      (b->childBone >= 0) ? &skinBones[b->childBone] : NULL;

  const float blendZone = 0.45f;

  // 1. Deforma cada vertice (x, y, z) no espaco do mundo com pesos suaves
  for (int i = 0; i < mesh->numV; i++) {
    float x = mesh->V[3 * i + 0];
    float y = mesh->V[3 * i + 1];
    float z = mesh->V[3 * i + 2];

    float wP = 0.0f, wC = 0.0f;
    if (parent && b->weldParentWeight > 0.0f && z < blendZone) {
      if (z <= 0.0f) {
        wP = b->weldParentWeight;
      } else {
        float t = z / blendZone;
        float s = t * t * (3.0f - 2.0f * t);
        wP = b->weldParentWeight * (1.0f - s);
      }
    }
    if (child && b->weldChildWeight > 0.0f && z > (1.0f - blendZone)) {
      if (z >= 1.0f) {
        wC = b->weldChildWeight;
      } else {
        float t = (z - (1.0f - blendZone)) / blendZone;
        float s = t * t * (3.0f - 2.0f * t);
        wC = b->weldChildWeight * s;
      }
    }
    float wA = 1.0f - wP - wC;

    // Posicao axial no osso atual, pai e filho (LBS da linha central)
    float zCm = z * b->length;
    float cA[3] = {b->p0[0] + zCm * b->dir[0], b->p0[1] + zCm * b->dir[1],
                   b->p0[2] + zCm * b->dir[2]};
    float cx = wA * cA[0], cy = wA * cA[1], cz = wA * cA[2];

    if (wP > 0.0f) {
      float cP[3] = {b->p0[0] + zCm * parent->dir[0],
                     b->p0[1] + zCm * parent->dir[1],
                     b->p0[2] + zCm * parent->dir[2]};
      cx += wP * cP[0];
      cy += wP * cP[1];
      cz += wP * cP[2];
    }
    if (wC > 0.0f) {
      float dzChild = (z - 1.0f) * b->length;
      float cC[3] = {b->p1[0] + dzChild * child->dir[0],
                     b->p1[1] + dzChild * child->dir[1],
                     b->p1[2] + dzChild * child->dir[2]};
      cx += wC * cC[0];
      cy += wC * cC[1];
      cz += wC * cC[2];
    }

    // Referencial ortonormal interpolado na secao transversal (evita colapso)
    float dBlend[3] = {wA * b->dir[0], wA * b->dir[1], wA * b->dir[2]};
    float rBlend[3] = {wA * b->right[0], wA * b->right[1], wA * b->right[2]};
    if (wP > 0.0f) {
      dBlend[0] += wP * parent->dir[0];
      dBlend[1] += wP * parent->dir[1];
      dBlend[2] += wP * parent->dir[2];
      rBlend[0] += wP * parent->right[0];
      rBlend[1] += wP * parent->right[1];
      rBlend[2] += wP * parent->right[2];
    }
    if (wC > 0.0f) {
      dBlend[0] += wC * child->dir[0];
      dBlend[1] += wC * child->dir[1];
      dBlend[2] += wC * child->dir[2];
      rBlend[0] += wC * child->right[0];
      rBlend[1] += wC * child->right[1];
      rBlend[2] += wC * child->right[2];
    }
    vec3Normalize(dBlend);
    float dotRD = vec3Dot(rBlend, dBlend);
    rBlend[0] -= dotRD * dBlend[0];
    rBlend[1] -= dotRD * dBlend[1];
    rBlend[2] -= dotRD * dBlend[2];
    vec3Normalize(rBlend);

    float fBlend[3];
    vec3Cross(dBlend, rBlend, fBlend);
    vec3Normalize(fBlend);

    float xCm = x * b->rx;
    float yCm = y * b->ry;
    mesh->curV[3 * i + 0] = cx + xCm * rBlend[0] + yCm * fBlend[0];
    mesh->curV[3 * i + 1] = cy + xCm * rBlend[1] + yCm * fBlend[1];
    mesh->curV[3 * i + 2] = cz + xCm * rBlend[2] + yCm * fBlend[2];

    // Deforma a normal correspondente ao vertice i
    if (i < mesh->numN) {
      float nx = mesh->N[3 * i + 0];
      float ny = mesh->N[3 * i + 1];
      float nz = mesh->N[3 * i + 2];
      float wn[3] = {nx * rBlend[0] + ny * fBlend[0] + nz * dBlend[0],
                     nx * rBlend[1] + ny * fBlend[1] + nz * dBlend[1],
                     nx * rBlend[2] + ny * fBlend[2] + nz * dBlend[2]};
      vec3Normalize(wn);
      mesh->curN[3 * i + 0] = wn[0];
      mesh->curN[3 * i + 1] = wn[1];
      mesh->curN[3 * i + 2] = wn[2];
    }
  }

  // 2. Desenha os triangulos deformados
  int lastMtl = -1;
  glBegin(GL_TRIANGLES);
  for (int f = 0; f < mesh->numF; f++) {
    const ObjTri *tri = &mesh->F[f];
    if (tri->mtl != lastMtl) {
      lastMtl = tri->mtl;
      applyMaterialByID(lastMtl);
    }
    for (int k = 0; k < 3; k++) {
      int vi = tri->v[k];
      int ni = tri->n[k];
      if (ni >= 0 && ni < mesh->numN)
        glNormal3fv(&mesh->curN[3 * ni]);
      if (vi >= 0 && vi < mesh->numV)
        glVertex3fv(&mesh->curV[3 * vi]);
    }
  }
  glEnd();
}

// Desenha um segmento do esqueleto (bone)
void renderBone(float x0, float y0, float z0, float x1, float y1, float z1) {
  GLdouble dir_x = x1 - x0;
  GLdouble dir_y = y1 - y0;
  GLdouble dir_z = z1 - z0;
  GLdouble bone_length = sqrt(dir_x * dir_x + dir_y * dir_y + dir_z * dir_z);

  static GLUquadricObj *quad_obj = NULL;
  if (quad_obj == NULL)
    quad_obj = gluNewQuadric();
  gluQuadricDrawStyle(quad_obj, GLU_FILL);
  gluQuadricNormals(quad_obj, GLU_SMOOTH);

  glPushMatrix();

  glTranslated(x0, y0, z0);

  double length;
  length = sqrt(dir_x * dir_x + dir_y * dir_y + dir_z * dir_z);
  if (length < 0.0001) {
    dir_x = 0.0;
    dir_y = 0.0;
    dir_z = 1.0;
    length = 1.0;
  }
  dir_x /= length;
  dir_y /= length;
  dir_z /= length;

  GLdouble up_x, up_y, up_z;
  up_x = 0.0;
  up_y = 1.0;
  up_z = 0.0;

  double side_x, side_y, side_z;
  side_x = up_y * dir_z - up_z * dir_y;
  side_y = up_z * dir_x - up_x * dir_z;
  side_z = up_x * dir_y - up_y * dir_x;

  length = sqrt(side_x * side_x + side_y * side_y + side_z * side_z);
  if (length < 0.0001) {
    side_x = 1.0;
    side_y = 0.0;
    side_z = 0.0;
    length = 1.0;
  }
  side_x /= length;
  side_y /= length;
  side_z /= length;

  up_x = dir_y * side_z - dir_z * side_y;
  up_y = dir_z * side_x - dir_x * side_z;
  up_z = dir_x * side_y - dir_y * side_x;

  GLdouble m[16] = {side_x, side_y, side_z, 0.0, up_x, up_y, up_z, 0.0,
                    dir_x,  dir_y,  dir_z,  0.0, 0.0,  0.0,  0.0,  1.0};
  glMultMatrixd(m);

  GLdouble radius = 3;   // raio
  GLdouble slices = 8.0; // fatias horizontais
  GLdouble stack = 3.0;  // fatias verticais

  // Desenha como cilindros
  gluCylinder(quad_obj, radius, radius, bone_length, slices, stack);

  glPopMatrix();
}

// Desenha um nodo da hierarquia (chamada recursiva - modo cilindrico)
void drawNode(Node *node) {
  int c = 0;
  glPushMatrix();

  if (node->channels == 6) {
    glTranslatef(node->channelData[0], node->channelData[1],
                 node->channelData[2]);
    c = 3;
  } else
    glTranslatef(node->offset[0], node->offset[1], node->offset[2]);

  if (node->channels >= 3) {
    switch (node->rotOrder) {
    case XYZ:
      glRotatef(node->channelData[c++], 1, 0, 0);
      glRotatef(node->channelData[c++], 0, 1, 0);
      glRotatef(node->channelData[c++], 0, 0, 1);
      break;
    case XZY:
      glRotatef(node->channelData[c++], 1, 0, 0);
      glRotatef(node->channelData[c++], 0, 0, 1);
      glRotatef(node->channelData[c++], 0, 1, 0);
      break;
    case YXZ:
      glRotatef(node->channelData[c++], 0, 1, 0);
      glRotatef(node->channelData[c++], 1, 0, 0);
      glRotatef(node->channelData[c++], 0, 0, 1);
      break;
    case YZX:
      glRotatef(node->channelData[c++], 0, 1, 0);
      glRotatef(node->channelData[c++], 0, 0, 1);
      glRotatef(node->channelData[c++], 1, 0, 0);
      break;
    case ZXY:
      glRotatef(node->channelData[c++], 0, 0, 1);
      glRotatef(node->channelData[c++], 1, 0, 0);
      glRotatef(node->channelData[c++], 0, 1, 0);
      break;
    case ZYX:
      glRotatef(node->channelData[c++], 0, 0, 1);
      glRotatef(node->channelData[c++], 0, 1, 0);
      glRotatef(node->channelData[c++], 1, 0, 0);
      break;
    }
  }

  if (node->numChildren == 0)
    renderBone(0, 0, 0, node->offset[0], node->offset[1], node->offset[2]);
  else if (node->numChildren == 1) {
    Node *child = node->children;
    renderBone(0, 0, 0, child->offset[0], child->offset[1], child->offset[2]);
  } else {
    int nc = 0;
    float center[3] = {0.0f, 0.0f, 0.0f};
    Node *child = node->children;
    while (child) {
      nc++;
      center[0] += child->offset[0];
      center[1] += child->offset[1];
      center[2] += child->offset[2];
      child = child->next;
    }
    center[0] /= (nc + 1);
    center[1] /= (nc + 1);
    center[2] /= (nc + 1);

    renderBone(0.0f, 0.0f, 0.0f, center[0], center[1], center[2]);

    child = node->children;
    while (child) {
      renderBone(center[0], center[1], center[2], child->offset[0],
                 child->offset[1], child->offset[2]);
      child = child->next;
    }
  }

  Node *child = node->children;
  while (child) {
    drawNode(child);
    child = child->next;
  }
  glPopMatrix();
}

void drawSkeleton() {
  if (useCharacterModel) {
    numSkinBones = 0;
    float identity[16];
    mat4Identity(identity);
    buildCharacterSkinTree(root, identity, -1);
    for (int i = 0; i < numSkinBones; i++) {
      deformAndDrawSkinnedBone(i);
    }
  } else {
    drawNode(root);
  }
}

void drawFrames() {
  glMatrixMode(GL_PROJECTION);
  glPushMatrix();
  glLoadIdentity();
  gluOrtho2D(0, width, 0, height);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
  float colors[2][3] = {{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}};
  int x, y;
  x = 10;
  y = height - 20;
  char buffer[256], linha2[256];
  if (slowMotion)
    sprintf(buffer, "Frame: %d  (camera lenta)", curFrame);
  else
    sprintf(buffer, "Frame: %d", curFrame);
  textoCongelamento(linha2);
  for (int i = 0; i < 2; i++) {
    glColor3fv(colors[i]);
    glWindowPos2i(x, y);
    for (int k = 0; k < strlen(buffer); k++)
      glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, buffer[k]);
    glWindowPos2i(x, y - 22);
    for (int k = 0; k < strlen(linha2); k++)
      glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, linha2[k]);
    x--;
    y++;
  }
  glMatrixMode(GL_PROJECTION);
  glPopMatrix();
  glMatrixMode(GL_MODELVIEW);
}

// **********************************************************************
//  Desenha um quadriculado para representar um piso
// **********************************************************************
void drawFloor() {
  float size = 50;
  int num_x = 100, num_z = 100;
  double ox, oz;
  glBegin(GL_QUADS);
  glNormal3d(0.0, 1.0, 0.0);
  ox = -(num_x * size) / 2;
  for (int x = 0; x < num_x; x++, ox += size) {
    oz = -(num_z * size) / 2;
    for (int z = 0; z < num_z; z++, oz += size) {
      if (((x + z) % 2) == 0)
        glColor3f(1.0, 1.0, 1.0);
      else
        glColor3f(0.8, 0.8, 0.8);
      glVertex3d(ox, 0.0, oz);
      glVertex3d(ox, 0.0, oz + size);
      glVertex3d(ox + size, 0.0, oz + size);
      glVertex3d(ox + size, 0.0, oz);
    }
  }
  glEnd();
}

// Função callback para eventos de botões do mouse
void mouse(int button, int state, int x, int y) {
  if (state == GLUT_DOWN) {
    // Salva os parâmetros atuais
    x_ini = x;
    y_ini = y;
    ObsIni[0] = Obs[0];
    ObsIni[1] = Obs[1];
    ObsIni[2] = Obs[2];
    rotX_ini = rotX;
    rotY_ini = rotY;
    bot = button;
  } else
    bot = -1;
}

// Função callback para eventos de movimento do mouse
#define SENS_ROT 5.0
#define SENS_OBS 5.0
void move(int x, int y) {
  // Botão esquerdo ?
  if (bot == GLUT_LEFT_BUTTON) {
    // Calcula diferenças
    int deltax = x_ini - x;
    int deltay = y_ini - y;
    // E modifica ângulos
    rotY = rotY_ini - deltax / SENS_ROT;
    rotX = rotX_ini - deltay / SENS_ROT;
  }
  // Botão direito ?
  else if (bot == GLUT_RIGHT_BUTTON) {
    // Calcula diferença
    int deltaz = y_ini - y;
    // E modifica distância do observador
    // Obs.x = x;
    // Obs.y = y;
    Obs[2] = ObsIni[2] - deltaz / SENS_OBS;
  }
  // PosicionaObservador();
  glutPostRedisplay();
}

// **********************************************************************
//  Posiciona observador
// **********************************************************************
void posUser() {
  // Set the clipping volume
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  gluPerspective(60, ratio, 0.01, 2000);

  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();

  // Especifica posição do observador e do alvo
  glTranslatef(Obs[0], Obs[1], Obs[2]);
  glRotatef(rotX, 1, 0, 0);
  glRotatef(rotY, 0, 1, 0);

  // Posiciona as luzes direcionais no espaco do mundo (iluminacao uniforme)
  float light0_position[] = {0.4f, 1.0f, 0.6f, 0.0f};
  float light1_position[] = {-0.6f, 0.3f, -0.7f, 0.0f};
  glLightfv(GL_LIGHT0, GL_POSITION, light0_position);
  glLightfv(GL_LIGHT1, GL_POSITION, light1_position);
}

// **********************************************************************
//  Callback para redimensionamento da janela OpenGL
// **********************************************************************
void reshape(int w, int h) {
  // Prevent a divide by zero, when window is too short
  // (you cant make a window of zero width).
  if (h == 0)
    h = 1;

  ratio = 1.0f * w / h;
  // Reset the coordinate system before modifying
  glMatrixMode(GL_PROJECTION);
  // glLoadIdentity();
  //  Set the viewport to be the entire window
  glViewport(0, 0, w, h);

  width = w;
  height = h;

  posUser();
}

// **********************************************************************
//  Callback para desenho da tela
// **********************************************************************
void display() {
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  posUser();

  glMatrixMode(GL_MODELVIEW);

  drawFloor();

  glPushMatrix();
  glColor3f(0.7, 0.0, 0.0); // vermelho (usado no modo cilindrico)
  drawSkeleton();
  glPopMatrix();

  drawFrames();

  glutSwapBuffers();
}

// **********************************************************************
//  Callback para eventos de teclado
// **********************************************************************
void keyboard(unsigned char key, int x, int y) {
  switch (key) {
  case 27: // Termina o programa qdo
    freeTree();
    exit(0); // a tecla ESC for pressionada
    break;

  case ' ': // ESPAÇO
    playing = !playing;
    break;

  case 'm':
  case 'M':
    useCharacterModel = !useCharacterModel;
    glutPostRedisplay();
    break;

  case '1':
    slowMotion ^= 1;
    subFrame = 0;
    printf("Camera lenta esta %s\n", slowMotion ? "ligada" : "desligada");
    apply();
    glutPostRedisplay();
    break;

  case '2':
    alternaCongelamento();
    glutPostRedisplay();
    break;

  default:
    break;
  }
}

// **********************************************************************
//  Callback para eventos de teclas especiais
// **********************************************************************
void arrow_keys(int a_keys, int x, int y) {
  float passo = 3.0;
  switch (a_keys) {
  case GLUT_KEY_RIGHT:
    if (totalFrames > 0 && ++curFrame >= totalFrames)
      curFrame = 0;
    apply();
    glutPostRedisplay();
    break;
  case GLUT_KEY_LEFT:
    if (totalFrames > 0 && --curFrame < 0)
      curFrame = totalFrames - 1;
    apply();
    glutPostRedisplay();
    break;
  case GLUT_KEY_UP:
    mudaSelecao(1);
    glutPostRedisplay();
    break;
  case GLUT_KEY_DOWN:
    mudaSelecao(-1);
    glutPostRedisplay();
    break;
  default:
    break;
  }
}

// **********************************************************************
//	Inicializa os parâmetros globais de OpenGL
// **********************************************************************
void init() {
  // Iluminacao global ambiente suave
  float global_ambient[] = {0.25f, 0.25f, 0.27f, 1.0f};
  glLightModelfv(GL_LIGHT_MODEL_AMBIENT, global_ambient);

  // Fonte de luz principal direcional suave (w = 0.0 evita estourar o piso)
  float light0_position[] = {0.4f, 1.0f, 0.6f, 0.0f};
  float light0_diffuse[] = {0.50f, 0.49f, 0.47f, 1.0f};
  float light0_specular[] = {0.06f, 0.06f, 0.06f, 1.0f};
  float light0_ambient[] = {0.05f, 0.05f, 0.05f, 1.0f};

  // Luz de preenchimento (fill light) discreta para suavizar sombras
  float light1_position[] = {-0.6f, 0.3f, -0.7f, 0.0f};
  float light1_diffuse[] = {0.20f, 0.22f, 0.25f, 1.0f};
  float light1_specular[] = {0.0f, 0.0f, 0.0f, 1.0f};
  float light1_ambient[] = {0.0f, 0.0f, 0.0f, 0.0f};

  float mat_specular[] = {0.08f, 0.08f, 0.08f, 1.0f};
  float mat_shininess[] = {20.0f};

  // Ajusta
  glLightfv(GL_LIGHT0, GL_POSITION, light0_position);
  glLightfv(GL_LIGHT0, GL_DIFFUSE, light0_diffuse);
  glLightfv(GL_LIGHT0, GL_SPECULAR, light0_specular);
  glLightfv(GL_LIGHT0, GL_AMBIENT, light0_ambient);

  glLightfv(GL_LIGHT1, GL_POSITION, light1_position);
  glLightfv(GL_LIGHT1, GL_DIFFUSE, light1_diffuse);
  glLightfv(GL_LIGHT1, GL_SPECULAR, light1_specular);
  glLightfv(GL_LIGHT1, GL_AMBIENT, light1_ambient);

  glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, mat_specular);
  glMaterialfv(GL_FRONT_AND_BACK, GL_SHININESS, mat_shininess);

  // Habilita estados necessarios
  glEnable(GL_LIGHT0);
  glEnable(GL_LIGHT1);
  glEnable(GL_LIGHTING);
  glEnable(GL_COLOR_MATERIAL);
  glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
  glEnable(GL_NORMALIZE);
  glEnable(GL_DEPTH_TEST);
  glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE);

  glClearColor(0.5, 0.5, 0.8, 0.0);

  initCharacterModels();

  #ifdef WIN32
  glWindowPos2i = (PFNGLWINDOWPOS2IPROC)wglGetProcAddress("glWindowPos2i");
  #endif

  angX = 0.0;
  angY = 0.0;
  rotY = 170;
  rotX = 35;
}
