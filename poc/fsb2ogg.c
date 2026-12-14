// Prueba 4 (PC): saca un sonido Vorbis de un banco FMOD (FSB5) de TU copia y lo envuelve en Ogg SIN recodificar.
// FMOD quita las cabeceras; las de todo el juego son las de libvorbisenc a calidad 0,55 (comprobado por CRC32).
// Uso: fsb2ogg <banco> <posicion> <bytes> <canales> <hz> <muestras> <salida.ogg | ->   (los datos los da fsb.py)
#include <vorbis/vorbisenc.h>
#include <vorbis/vorbisfile.h>
#include <stdio.h>
#include <stdlib.h>
int main(int c, char** v) {
    if (c < 8) return 2;
    FILE* f = fopen(v[1], "rb"); long pos = atol(v[2]), tam = atol(v[3]); int ch = atoi(v[4]), hz = atoi(v[5]); long long n = atoll(v[6]);
    unsigned char* d = malloc(tam); fseek(f, pos, SEEK_SET); if (fread(d, 1, tam, f) != (size_t)tam) return 1;
    vorbis_info vi; vorbis_info_init(&vi); if (vorbis_encode_init_vbr(&vi, ch, hz, 0.55f)) return 1;
    vorbis_comment vc; vorbis_comment_init(&vc); vorbis_dsp_state vd; vorbis_analysis_init(&vd, &vi);
    ogg_packet p[3]; vorbis_analysis_headerout(&vd, &vc, p, p + 1, p + 2);
    // un vorbis_info de descodificar, para saber el tamano de bloque de cada paquete
    vorbis_info di; vorbis_comment dc; vorbis_info_init(&di); vorbis_comment_init(&dc);
    for (int i = 0; i < 3; i++) if (vorbis_synthesis_headerin(&di, &dc, p + i)) return 1;
    vorbis_dsp_state sd; vorbis_block vb; vorbis_synthesis_init(&sd, &di); vorbis_block_init(&sd, &vb);
    FILE* o = v[7][0] == '-' ? NULL : fopen(v[7], "wb"); ogg_stream_state os; ogg_stream_init(&os, 1); ogg_page og;
    for (int i = 0; i < 3; i++) ogg_stream_packetin(&os, p + i);
    while (ogg_stream_flush(&os, &og)) if (o) { fwrite(og.header, 1, og.header_len, o); fwrite(og.body, 1, og.body_len, o); }
    long q = 0, prev = 0, malos = 0; long long g = 0, dec = 0; int np = 0;
    while (q + 2 <= tam) {
        int l = d[q] | d[q + 1] << 8; q += 2; if (!l || q + l > tam) break;
        ogg_packet k = {d + q, l, 0, 0, 0, np + 3};
        long bs = vorbis_packet_blocksize(&di, &k); if (bs < 0) { malos++; q += l; continue; }
        if (prev) g += (prev + bs) / 4;
        prev = bs; q += l; np++;
        if (vorbis_synthesis(&vb, &k)) malos++; else { vorbis_synthesis_blockin(&sd, &vb); int m; while ((m = vorbis_synthesis_pcmout(&sd, NULL)) > 0) { dec += m; vorbis_synthesis_read(&sd, m); } }
        int l2 = q + 2 <= tam ? d[q] | d[q + 1] << 8 : 0;
        k.e_o_s = !l2 || q + 2 + l2 > tam; k.granulepos = k.e_o_s && g > n ? n : g;
        ogg_stream_packetin(&os, &k);
        while (k.e_o_s ? ogg_stream_flush(&os, &og) : ogg_stream_pageout(&os, &og)) if (o) { fwrite(og.header, 1, og.header_len, o); fwrite(og.body, 1, og.body_len, o); }
    }
    if (o) fclose(o);
    if (malos || dec < n || dec > n + 4096) printf("RARO ");
    printf("%d paquetes, %ld malos, %lld muestras de %lld\n", np, malos, dec, n);
    return malos != 0;
}
