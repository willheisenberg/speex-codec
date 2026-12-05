/* Python bindings for the Speex codec (libspeex 1.2.1, vendored).
 *
 * Built against the stable ABI (Py_LIMITED_API, Python 3.10+): one wheel per platform.
 */
#define PY_SSIZE_T_CLEAN
#define Py_LIMITED_API 0x030A0000
#include <Python.h>

#include <speex/speex.h>

/* Largest packet a frame can produce (ultra-wideband, quality 10, plus headroom). */
#define MAX_PACKET 1024
/* A packet never holds more frames than this (guards against corrupt input). */
#define MAX_FRAMES_PER_PACKET 32

static const SpeexMode *
get_mode(int mode)
{
    if (mode < 0 || mode >= SPEEX_NB_MODES) {
        PyErr_Format(PyExc_ValueError, "mode must be 0 (narrowband), 1 (wideband) or 2 (ultra-wideband), not %d",
                     mode);
        return NULL;
    }
    return speex_lib_get_mode(mode);
}

/* ---------------------------------------------------------------------------------------------- Encoder */

typedef struct {
    PyObject_HEAD
    void *state;
    SpeexBits bits;
    int frame_size;
    int sample_rate;
} EncoderObject;

static int
Encoder_init(EncoderObject *self, PyObject *args, PyObject *kwds)
{
    static char *kwlist[] = {"mode", "quality", "complexity", "vbr", NULL};
    int mode = 0, quality = 8, complexity = -1, vbr = 0;

    if (!PyArg_ParseTupleAndKeywords(args, kwds, "|iiip", kwlist, &mode, &quality, &complexity, &vbr))
        return -1;
    const SpeexMode *m = get_mode(mode);
    if (m == NULL)
        return -1;
    if (quality < 0 || quality > 10) {
        PyErr_SetString(PyExc_ValueError, "quality must be between 0 and 10");
        return -1;
    }
    if (complexity != -1 && (complexity < 1 || complexity > 10)) {
        PyErr_SetString(PyExc_ValueError, "complexity must be between 1 and 10");
        return -1;
    }
    if (self->state != NULL) {
        PyErr_SetString(PyExc_RuntimeError, "Encoder already initialized");
        return -1;
    }
    self->state = speex_encoder_init(m);
    if (self->state == NULL) {
        PyErr_NoMemory();
        return -1;
    }
    speex_bits_init(&self->bits);
    speex_encoder_ctl(self->state, SPEEX_SET_QUALITY, &quality);
    if (complexity != -1)
        speex_encoder_ctl(self->state, SPEEX_SET_COMPLEXITY, &complexity);
    if (vbr) {
        speex_encoder_ctl(self->state, SPEEX_SET_VBR, &vbr);
        float vbr_quality = (float)quality;
        speex_encoder_ctl(self->state, SPEEX_SET_VBR_QUALITY, &vbr_quality);
    }
    speex_encoder_ctl(self->state, SPEEX_GET_FRAME_SIZE, &self->frame_size);
    speex_encoder_ctl(self->state, SPEEX_GET_SAMPLING_RATE, &self->sample_rate);
    return 0;
}

static void
Encoder_dealloc(EncoderObject *self)
{
    if (self->state != NULL) {
        speex_encoder_destroy(self->state);
        speex_bits_destroy(&self->bits);
        self->state = NULL;
    }
    PyTypeObject *tp = Py_TYPE(self);
    freefunc tp_free = (freefunc)PyType_GetSlot(tp, Py_tp_free);
    tp_free(self);
    Py_DECREF(tp);
}

static PyObject *
Encoder_encode(EncoderObject *self, PyObject *args)
{
    const char *pcm;
    Py_ssize_t len;

    if (!PyArg_ParseTuple(args, "y#:encode", &pcm, &len))
        return NULL;
    if (self->state == NULL) {
        PyErr_SetString(PyExc_RuntimeError, "Encoder not initialized");
        return NULL;
    }
    if (len != (Py_ssize_t)self->frame_size * 2) {
        PyErr_Format(PyExc_ValueError, "expected one frame of %d samples (%d bytes of s16le), got %zd bytes",
                     self->frame_size, self->frame_size * 2, len);
        return NULL;
    }
    spx_int16_t samples[640]; /* ultra-wideband frame = 640 samples */
    for (int i = 0; i < self->frame_size; i++) /* explicit little-endian, independent of the host */
        samples[i] = (spx_int16_t)((unsigned char)pcm[2 * i] | ((unsigned char)pcm[2 * i + 1] << 8));

    char out[MAX_PACKET];
    int n;
    Py_BEGIN_ALLOW_THREADS
    speex_bits_reset(&self->bits);
    speex_encode_int(self->state, samples, &self->bits);
    speex_bits_insert_terminator(&self->bits);
    n = speex_bits_write(&self->bits, out, MAX_PACKET);
    Py_END_ALLOW_THREADS
    return PyBytes_FromStringAndSize(out, n);
}

static PyObject *
Encoder_get_frame_size(EncoderObject *self, void *closure)
{
    return PyLong_FromLong(self->frame_size);
}

static PyObject *
Encoder_get_sample_rate(EncoderObject *self, void *closure)
{
    return PyLong_FromLong(self->sample_rate);
}

static PyMethodDef Encoder_methods[] = {
    {"encode", (PyCFunction)Encoder_encode, METH_VARARGS,
     "encode(pcm: bytes) -> bytes\n\nEncode one frame of signed 16-bit little-endian mono PCM "
     "(frame_size samples) into one Speex packet."},
    {NULL, NULL, 0, NULL},
};

static PyGetSetDef Encoder_getset[] = {
    {"frame_size", (getter)Encoder_get_frame_size, NULL, "Samples per frame (160 narrowband, 320 wideband).",
     NULL},
    {"sample_rate", (getter)Encoder_get_sample_rate, NULL, "Sampling rate in Hz.", NULL},
    {NULL},
};

static PyType_Slot Encoder_slots[] = {
    {Py_tp_doc, "Encoder(mode=0, quality=8, complexity=None, vbr=False)\n\n"
                "Speex encoder. mode: 0 narrowband (8 kHz), 1 wideband (16 kHz), 2 ultra-wideband (32 kHz)."},
    {Py_tp_new, PyType_GenericNew},
    {Py_tp_init, Encoder_init},
    {Py_tp_dealloc, Encoder_dealloc},
    {Py_tp_methods, Encoder_methods},
    {Py_tp_getset, Encoder_getset},
    {0, NULL},
};

static PyType_Spec Encoder_spec = {
    "speex_codec._speex.Encoder", sizeof(EncoderObject), 0, Py_TPFLAGS_DEFAULT, Encoder_slots,
};

/* ---------------------------------------------------------------------------------------------- Decoder */

typedef struct {
    PyObject_HEAD
    void *state;
    SpeexBits bits;
    int frame_size;
    int sample_rate;
} DecoderObject;

static int
Decoder_init(DecoderObject *self, PyObject *args, PyObject *kwds)
{
    static char *kwlist[] = {"mode", "enhance", NULL};
    int mode = 0, enhance = 1;

    if (!PyArg_ParseTupleAndKeywords(args, kwds, "|ip", kwlist, &mode, &enhance))
        return -1;
    const SpeexMode *m = get_mode(mode);
    if (m == NULL)
        return -1;
    if (self->state != NULL) {
        PyErr_SetString(PyExc_RuntimeError, "Decoder already initialized");
        return -1;
    }
    self->state = speex_decoder_init(m);
    if (self->state == NULL) {
        PyErr_NoMemory();
        return -1;
    }
    speex_bits_init(&self->bits);
    speex_decoder_ctl(self->state, SPEEX_SET_ENH, &enhance);
    speex_decoder_ctl(self->state, SPEEX_GET_FRAME_SIZE, &self->frame_size);
    speex_decoder_ctl(self->state, SPEEX_GET_SAMPLING_RATE, &self->sample_rate);
    return 0;
}

static void
Decoder_dealloc(DecoderObject *self)
{
    if (self->state != NULL) {
        speex_decoder_destroy(self->state);
        speex_bits_destroy(&self->bits);
        self->state = NULL;
    }
    PyTypeObject *tp = Py_TYPE(self);
    freefunc tp_free = (freefunc)PyType_GetSlot(tp, Py_tp_free);
    tp_free(self);
    Py_DECREF(tp);
}

static void
to_le(char *dst, const spx_int16_t *src, int n)
{
    for (int i = 0; i < n; i++) {
        unsigned short v = (unsigned short)src[i];
        dst[2 * i] = (char)(v & 0xFF);
        dst[2 * i + 1] = (char)(v >> 8);
    }
}

static PyObject *
Decoder_decode(DecoderObject *self, PyObject *args)
{
    PyObject *arg;
    if (!PyArg_ParseTuple(args, "O:decode", &arg))
        return NULL;
    if (self->state == NULL) {
        PyErr_SetString(PyExc_RuntimeError, "Decoder not initialized");
        return NULL;
    }
    spx_int16_t samples[640];
    int fs = self->frame_size;

    if (arg == Py_None) { /* lost packet: the decoder fills in one frame */
        char out[1280];
        Py_BEGIN_ALLOW_THREADS
        speex_decode_int(self->state, NULL, samples);
        Py_END_ALLOW_THREADS
        to_le(out, samples, fs);
        return PyBytes_FromStringAndSize(out, (Py_ssize_t)fs * 2);
    }

    const char *packet;
    Py_ssize_t len;
    if (!PyArg_Parse(arg, "y#", &packet, &len))
        return NULL;
    if (len > MAX_PACKET * MAX_FRAMES_PER_PACKET) {
        PyErr_SetString(PyExc_ValueError, "packet too large");
        return NULL;
    }
    char *out = PyMem_Malloc((size_t)fs * 2 * MAX_FRAMES_PER_PACKET);
    if (out == NULL)
        return PyErr_NoMemory();
    int frames = 0;
    Py_BEGIN_ALLOW_THREADS
    speex_bits_read_from(&self->bits, (char *)packet, (int)len);
    while (frames < MAX_FRAMES_PER_PACKET && speex_bits_remaining(&self->bits) >= 5) {
        if (speex_decode_int(self->state, &self->bits, samples) != 0)
            break; /* -1 end of stream (terminator), -2 corrupt */
        to_le(out + (size_t)frames * fs * 2, samples, fs);
        frames++;
    }
    Py_END_ALLOW_THREADS
    PyObject *result = PyBytes_FromStringAndSize(out, (Py_ssize_t)frames * fs * 2);
    PyMem_Free(out);
    return result;
}

static PyObject *
Decoder_get_frame_size(DecoderObject *self, void *closure)
{
    return PyLong_FromLong(self->frame_size);
}

static PyObject *
Decoder_get_sample_rate(DecoderObject *self, void *closure)
{
    return PyLong_FromLong(self->sample_rate);
}

static PyMethodDef Decoder_methods[] = {
    {"decode", (PyCFunction)Decoder_decode, METH_VARARGS,
     "decode(packet: bytes | None) -> bytes\n\nDecode one Speex packet (one or more frames) into signed "
     "16-bit little-endian mono PCM. None stands for a lost packet: one frame is concealed."},
    {NULL, NULL, 0, NULL},
};

static PyGetSetDef Decoder_getset[] = {
    {"frame_size", (getter)Decoder_get_frame_size, NULL, "Samples per frame (160 narrowband, 320 wideband).",
     NULL},
    {"sample_rate", (getter)Decoder_get_sample_rate, NULL, "Sampling rate in Hz.", NULL},
    {NULL},
};

static PyType_Slot Decoder_slots[] = {
    {Py_tp_doc, "Decoder(mode=0, enhance=True)\n\n"
                "Speex decoder. mode: 0 narrowband (8 kHz), 1 wideband (16 kHz), 2 ultra-wideband (32 kHz)."},
    {Py_tp_new, PyType_GenericNew},
    {Py_tp_init, Decoder_init},
    {Py_tp_dealloc, Decoder_dealloc},
    {Py_tp_methods, Decoder_methods},
    {Py_tp_getset, Decoder_getset},
    {0, NULL},
};

static PyType_Spec Decoder_spec = {
    "speex_codec._speex.Decoder", sizeof(DecoderObject), 0, Py_TPFLAGS_DEFAULT, Decoder_slots,
};

/* ---------------------------------------------------------------------------------------------- module */

static int
module_exec(PyObject *module)
{
    PyObject *enc = PyType_FromSpec(&Encoder_spec);
    if (enc == NULL || PyModule_AddObject(module, "Encoder", enc) < 0) {
        Py_XDECREF(enc);
        return -1;
    }
    PyObject *dec = PyType_FromSpec(&Decoder_spec);
    if (dec == NULL || PyModule_AddObject(module, "Decoder", dec) < 0) {
        Py_XDECREF(dec);
        return -1;
    }
    const char *version = NULL;
    speex_lib_ctl(SPEEX_LIB_GET_VERSION_STRING, &version);
    if (PyModule_AddStringConstant(module, "SPEEX_VERSION", version ? version : "unknown") < 0)
        return -1;
    return 0;
}

static PyModuleDef_Slot module_slots[] = {
    {Py_mod_exec, module_exec},
    {0, NULL},
};

static struct PyModuleDef module_def = {
    PyModuleDef_HEAD_INIT, "_speex", "Speex codec (libspeex 1.2.1).", 0, NULL, module_slots,
};

PyMODINIT_FUNC
PyInit__speex(void)
{
    return PyModuleDef_Init(&module_def);
}
