/* view_tables.h - the renderer's three tables with one entry per screen column or row.
 *
 * The original keeps them in fixed places sized for 640x480. The standalone build has its own, large
 * enough for the views of render_world_view_into. The names are canonical addresses, as G8/G16/G32
 * and GADDR expect. */
#ifndef ROTH_VIEW_TABLES_H
#define ROTH_VIEW_TABLES_H

#ifdef ROTH_STANDALONE
#define VIEW_MAX_W 3840
#define VIEW_MAX_H 2160
#define VIEW_SPAN_RECORDS (VIEW_MAX_H + 162)                  /* the original has 480 + 162 */
extern uint32_t g_view_row_offsets[VIEW_MAX_H];
extern uint32_t g_view_span_records[VIEW_SPAN_RECORDS * 6];
extern uint8_t  g_view_column_angles[VIEW_MAX_W + 8];
extern uint8_t  g_view_column_angles_copy[VIEW_MAX_W];
extern uint32_t g_view_focal_w;
extern int32_t  g_view_near;                                 /* nothing closer than this is drawn, 8.8 */
#define VIEW_NEAR             g_view_near
extern uint32_t g_view_sky_step;                             /* rows of the sky per row of the view, 16.16; 0: as the game */
extern int      g_view_shared_lists;                         /* walls and visits share the room, see renderer.c */
extern int      g_view_cut_walls;
enum { WALLS_END = 0xac00, VISITS_END = 0xfbfe };             /* 0xfc00: list of up to 511 sectors, 88 bytes of walls or more each */
void view_mirrors_forget(void);                              /* the map is about to go */
#define VT_CANON(table) ((uint32_t)(uintptr_t)(table) - OBJ_DELTA)
#define VT_ROW_OFFSETS        VT_CANON(g_view_row_offsets)
#define VT_SPAN_RECORDS       VT_CANON(g_view_span_records)
#define VT_COLUMN_ANGLES      VT_CANON(g_view_column_angles)
#define VT_COLUMN_ANGLES_COPY VT_CANON(g_view_column_angles_copy)
#else
#define VIEW_SPAN_RECORDS     642
#define VIEW_NEAR             0x1000
#define VT_ROW_OFFSETS        VA_g_scanline_dest_offset_table
#define VT_SPAN_RECORDS       VA_g_floorceil_span_records
#define VT_COLUMN_ANGLES      VA_g_render_column_source_table
#define VT_COLUMN_ANGLES_COPY VA_g_projection_table_backup
#endif

#endif
