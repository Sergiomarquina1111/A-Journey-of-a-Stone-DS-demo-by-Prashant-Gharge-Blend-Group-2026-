// Global Variables

typedef struct Model
{
    float* translate;
    float* rotate;
    float* scale;
    int isEditorRequired;
};

typedef void (*RenderFuncPtr)
(
    Model* modelObject
);

extern const RenderFuncPtr drawObjects[3];
