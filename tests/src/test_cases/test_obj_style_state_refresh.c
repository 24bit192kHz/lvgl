#if LV_BUILD_TEST
#include "../lvgl.h"
#include "../../lvgl_private.h"

#include "unity/unity.h"

/* Tests that a scrollbar-only redraw-only state change does not refresh the child subtree. */

static uint32_t child_style_changed_count;

static void count_style_changed_cb(lv_event_t * e)
{
    if(lv_event_get_code(e) == LV_EVENT_STYLE_CHANGED) child_style_changed_count++;
}

void setUp(void)
{
    child_style_changed_count = 0;
}

void tearDown(void)
{
    lv_obj_clean(lv_screen_active());
}

/* Build a 2-level subtree with a `LV_EVENT_STYLE_CHANGED` counter on every
 * descendant (not on `parent`, which gets its own event on a state change).
 * Render it once: state changes only refresh already-rendered objects, so
 * without a render the toggles below would be skipped and the tests would pass
 * for the wrong reason. */
static lv_obj_t * build_rendered_subtree(void)
{
    lv_obj_t * parent = lv_obj_create(lv_screen_active());
    lv_obj_set_size(parent, 200, 200);

    for(uint32_t i = 0; i < 3; i++) {
        lv_obj_t * child = lv_obj_create(parent);
        lv_obj_add_event_cb(child, count_style_changed_cb, LV_EVENT_STYLE_CHANGED, NULL);
        for(uint32_t j = 0; j < 2; j++) {
            lv_obj_t * grandchild = lv_obj_create(child);
            lv_obj_add_event_cb(grandchild, count_style_changed_cb, LV_EVENT_STYLE_CHANGED, NULL);
        }
    }

    lv_refr_now(NULL);
    return parent;
}

void test_active_state_style_changes_refresh_layout(void)
{
    lv_style_t base_style;
    lv_style_init(&base_style);
    lv_style_set_width(&base_style, 100);

    lv_style_t checked_style;
    lv_style_init(&checked_style);
    lv_style_set_width(&checked_style, 150);

    lv_obj_t * obj = lv_obj_create(lv_screen_active());
    lv_obj_add_style(obj, &base_style, LV_PART_MAIN);
    lv_obj_add_state(obj, LV_STATE_CHECKED);
    lv_obj_update_layout(obj);
    TEST_ASSERT_EQUAL(100, lv_obj_get_width(obj));

    lv_obj_add_style(obj, &checked_style, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_update_layout(obj);
    TEST_ASSERT_EQUAL(150, lv_obj_get_width(obj));

    lv_obj_set_style_width(obj, 175, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_update_layout(obj);
    TEST_ASSERT_EQUAL(175, lv_obj_get_width(obj));

    TEST_ASSERT_TRUE(lv_obj_remove_local_style_prop(obj, LV_STYLE_WIDTH,
                                                    LV_PART_MAIN | LV_STATE_CHECKED));
    lv_obj_update_layout(obj);
    TEST_ASSERT_EQUAL(150, lv_obj_get_width(obj));

    lv_obj_remove_style(obj, &base_style, LV_PART_MAIN);
    lv_obj_remove_style(obj, &checked_style, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_style_reset(&base_style);
    lv_style_reset(&checked_style);
}

/* A redraw-only, scrollbar-only state change must not reach any descendant. */
void test_scrollbar_redraw_state_does_not_cascade_to_children(void)
{
    lv_obj_t * parent = build_rendered_subtree();

    lv_style_t scrollbar_scrolled;
    lv_style_init(&scrollbar_scrolled);
    lv_style_set_bg_opa(&scrollbar_scrolled, LV_OPA_COVER); /* redraw-only property */
    lv_obj_add_style(parent, &scrollbar_scrolled, LV_PART_SCROLLBAR | LV_STATE_SCROLLED);

    /* Reset after the subtree setup (which emits its own STYLE_CHANGED events)
     * so the count reflects only the state change below. */
    child_style_changed_count = 0;
    lv_obj_add_state(parent, LV_STATE_SCROLLED);
    lv_obj_remove_state(parent, LV_STATE_SCROLLED);

    TEST_ASSERT_EQUAL(0, child_style_changed_count);

    lv_obj_remove_style(parent, &scrollbar_scrolled, LV_PART_SCROLLBAR | LV_STATE_SCROLLED);
    lv_style_reset(&scrollbar_scrolled);
}

/* A main-part state change must still cascade into the subtree. */
void test_main_part_state_still_cascades_to_children(void)
{
    lv_obj_t * parent = build_rendered_subtree();

    lv_style_t main_user_1;
    lv_style_init(&main_user_1);
    lv_style_set_pad_all(&main_user_1, 20);
    lv_obj_add_style(parent, &main_user_1, LV_PART_MAIN | LV_STATE_USER_1);

    child_style_changed_count = 0;
    lv_obj_add_state(parent, LV_STATE_USER_1);

    TEST_ASSERT_GREATER_THAN(0, child_style_changed_count);

    lv_obj_remove_style(parent, &main_user_1, LV_PART_MAIN | LV_STATE_USER_1);
    lv_style_reset(&main_user_1);
}

/* A layout-affecting scrollbar change must not take the redraw fast path: it
 * classifies as a layout difference and still cascades via the full refresh. */
void test_scrollbar_layout_state_still_cascades_to_children(void)
{
    lv_obj_t * parent = build_rendered_subtree();

    lv_style_t scrollbar_layout;
    lv_style_init(&scrollbar_layout);
    lv_style_set_width(&scrollbar_layout, 30); /* layout-affecting property */
    lv_obj_add_style(parent, &scrollbar_layout, LV_PART_SCROLLBAR | LV_STATE_USER_1);

    child_style_changed_count = 0;
    lv_obj_add_state(parent, LV_STATE_USER_1);

    TEST_ASSERT_GREATER_THAN(0, child_style_changed_count);

    lv_obj_remove_style(parent, &scrollbar_layout, LV_PART_SCROLLBAR | LV_STATE_USER_1);
    lv_style_reset(&scrollbar_layout);
}

/* A redraw-only change spanning more than one part is reported as LV_PART_ANY,
 * so it must not take the scrollbar fast path and still cascades. */
void test_multi_part_redraw_state_cascades_to_children(void)
{
    lv_obj_t * parent = build_rendered_subtree();

    lv_style_t main_redraw;
    lv_style_init(&main_redraw);
    lv_style_set_bg_color(&main_redraw, lv_color_hex(0x123456));
    lv_obj_add_style(parent, &main_redraw, LV_PART_MAIN | LV_STATE_USER_1);

    lv_style_t scrollbar_redraw;
    lv_style_init(&scrollbar_redraw);
    lv_style_set_bg_opa(&scrollbar_redraw, LV_OPA_COVER);
    lv_obj_add_style(parent, &scrollbar_redraw, LV_PART_SCROLLBAR | LV_STATE_USER_1);

    child_style_changed_count = 0;
    lv_obj_add_state(parent, LV_STATE_USER_1);

    TEST_ASSERT_GREATER_THAN(0, child_style_changed_count);

    lv_obj_remove_style(parent, &main_redraw, LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_remove_style(parent, &scrollbar_redraw, LV_PART_SCROLLBAR | LV_STATE_USER_1);
    lv_style_reset(&main_redraw);
    lv_style_reset(&scrollbar_redraw);
}

static lv_obj_t * create_obj_with_running_width_transition(lv_style_t * base_style,
                                                           lv_style_t * pressed_style,
                                                           lv_style_transition_dsc_t * transition_dsc)
{
    static const lv_style_prop_t transition_props[] = {LV_STYLE_WIDTH, LV_STYLE_PROP_INV};

    lv_style_init(base_style);
    lv_style_set_width(base_style, 100);

    lv_style_init(pressed_style);
    lv_style_set_width(pressed_style, 200);

    lv_obj_t * obj = lv_obj_create(lv_screen_active());
    lv_obj_add_style(obj, base_style, LV_PART_MAIN);
    lv_obj_add_style(obj, pressed_style, LV_PART_MAIN | LV_STATE_PRESSED);

    lv_style_transition_dsc_init(transition_dsc, transition_props, lv_anim_path_linear, 1000, 0, NULL);
    lv_obj_set_style_transition(obj, transition_dsc, LV_PART_MAIN);

    /*Transitions are created only after the object has been rendered.*/
    lv_refr_now(NULL);
    lv_obj_add_state(obj, LV_STATE_PRESSED);
    lv_test_wait(100);

    int32_t width = lv_obj_get_style_width(obj, LV_PART_MAIN);
    TEST_ASSERT_GREATER_THAN_INT32(100, width);
    TEST_ASSERT_LESS_THAN_INT32(200, width);

    return obj;
}

void test_add_style_with_state_stops_running_transition(void)
{
    lv_style_t base_style;
    lv_style_t pressed_style;
    lv_style_t replacement_style;
    lv_style_transition_dsc_t transition_dsc;

    lv_obj_t * obj = create_obj_with_running_width_transition(&base_style, &pressed_style, &transition_dsc);

    lv_style_init(&replacement_style);
    lv_style_set_width(&replacement_style, 300);
    lv_obj_add_style(obj, &replacement_style, LV_PART_MAIN | LV_STATE_PRESSED);

    TEST_ASSERT_EQUAL_INT32(300, lv_obj_get_style_width(obj, LV_PART_MAIN));

    lv_obj_delete(obj);
    lv_style_reset(&base_style);
    lv_style_reset(&pressed_style);
    lv_style_reset(&replacement_style);
}

void test_replace_style_with_state_stops_running_transition(void)
{
    lv_style_t base_style;
    lv_style_t pressed_style;
    lv_style_t replacement_style;
    lv_style_transition_dsc_t transition_dsc;

    lv_obj_t * obj = create_obj_with_running_width_transition(&base_style, &pressed_style, &transition_dsc);

    lv_style_init(&replacement_style);
    lv_style_set_width(&replacement_style, 300);
    TEST_ASSERT_TRUE(lv_obj_replace_style(obj, &pressed_style, &replacement_style,
                                          LV_PART_MAIN | LV_STATE_PRESSED));

    TEST_ASSERT_EQUAL_INT32(300, lv_obj_get_style_width(obj, LV_PART_MAIN));

    lv_obj_delete(obj);
    lv_style_reset(&base_style);
    lv_style_reset(&pressed_style);
    lv_style_reset(&replacement_style);
}

#define MAX_INVALIDATED_AREAS 16
static lv_area_t invalidated_areas[MAX_INVALIDATED_AREAS];
static uint32_t invalidated_area_cnt;

static void record_invalidated_area_cb(lv_event_t * e)
{
    const lv_area_t * area = lv_event_get_param(e);
    if(invalidated_area_cnt < MAX_INVALIDATED_AREAS) invalidated_areas[invalidated_area_cnt] = *area;
    invalidated_area_cnt++;
}

static void record_invalidated_areas(bool en)
{
    lv_display_remove_event_cb_with_user_data(lv_display_get_default(), record_invalidated_area_cb, NULL);
    if(en) {
        invalidated_area_cnt = 0;
        lv_display_add_event_cb(lv_display_get_default(), record_invalidated_area_cb, LV_EVENT_INVALIDATE_AREA, NULL);
    }
}

/* Check that something was invalidated, and all of it is in the scrollbars of `obj`. */
static void assert_only_scrollbars_invalidated(lv_obj_t * obj)
{
    lv_area_t hor_area;
    lv_area_t ver_area;
    lv_obj_get_scrollbar_area(obj, &hor_area, &ver_area);

    TEST_ASSERT_GREATER_THAN_UINT32(0, invalidated_area_cnt);
    TEST_ASSERT_LESS_OR_EQUAL_UINT32(MAX_INVALIDATED_AREAS, invalidated_area_cnt);
    for(uint32_t i = 0; i < invalidated_area_cnt; i++) {
        bool in_hor = lv_area_is_in(&invalidated_areas[i], &hor_area, 0);
        bool in_ver = lv_area_is_in(&invalidated_areas[i], &ver_area, 0);
        TEST_ASSERT_TRUE(in_hor || in_ver);
    }
}

/* A rendered 100x100 Widget, scrollable in both directions, with only the given scrollbar styles. */
static lv_obj_t * create_scrollable(lv_style_t * scrollbar_style, lv_style_t * scrollbar_scrolled_style)
{
    lv_obj_t * obj = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(obj);
    lv_obj_set_size(obj, 100, 100);
    lv_obj_add_style(obj, scrollbar_style, LV_PART_SCROLLBAR);
    lv_obj_add_style(obj, scrollbar_scrolled_style, LV_PART_SCROLLBAR | LV_STATE_SCROLLED);

    /*Transparent, so that `obj` is drawn too: state changes animate only rendered Widgets*/
    lv_obj_t * content = lv_obj_create(obj);
    lv_obj_remove_style_all(content);
    lv_obj_set_size(content, 200, 200);

    lv_refr_now(NULL);
    return obj;
}

static void init_scrollbar_style(lv_style_t * style)
{
    lv_style_init(style);
    lv_style_set_width(style, 4);
    lv_style_set_pad_all(style, 10);
    lv_style_set_bg_color(style, lv_color_black());
    lv_style_set_bg_opa(style, LV_OPA_40);
}

/* The scrollbars are drawn only in their areas, so a redraw-only change must not
 * redraw the whole Widget. */
void test_scrollbar_redraw_state_invalidates_only_the_scrollbars(void)
{
    lv_style_t scrollbar;
    init_scrollbar_style(&scrollbar);
    lv_style_t scrollbar_scrolled;
    lv_style_init(&scrollbar_scrolled);
    lv_style_set_bg_opa(&scrollbar_scrolled, LV_OPA_COVER);
    lv_obj_t * obj = create_scrollable(&scrollbar, &scrollbar_scrolled);

    record_invalidated_areas(true);
    lv_obj_add_state(obj, LV_STATE_SCROLLED);
    assert_only_scrollbars_invalidated(obj);

    record_invalidated_areas(true);
    lv_obj_remove_state(obj, LV_STATE_SCROLLED);
    assert_only_scrollbars_invalidated(obj);
    record_invalidated_areas(false);

    lv_obj_delete(obj);
    lv_style_reset(&scrollbar);
    lv_style_reset(&scrollbar_scrolled);
}

/* The default theme fades the scrollbars when scrolling starts and ends. Each step of
 * such a transition must redraw only the scrollbars, not the whole Widget. */
void test_scrollbar_transition_invalidates_only_the_scrollbars(void)
{
    static const lv_style_prop_t transition_props[] = {LV_STYLE_BG_OPA, LV_STYLE_PROP_INV};
    lv_style_transition_dsc_t transition_dsc;
    lv_style_transition_dsc_init(&transition_dsc, transition_props, lv_anim_path_linear, 100, 0, NULL);

    lv_style_t scrollbar;
    init_scrollbar_style(&scrollbar);
    lv_style_set_transition(&scrollbar, &transition_dsc);
    lv_style_t scrollbar_scrolled;
    lv_style_init(&scrollbar_scrolled);
    lv_style_set_bg_opa(&scrollbar_scrolled, LV_OPA_COVER);
    lv_obj_t * obj = create_scrollable(&scrollbar, &scrollbar_scrolled);

    lv_obj_add_state(obj, LV_STATE_SCROLLED);
    /*Redraw, as an already invalidated Widget is not invalidated again*/
    lv_refr_now(NULL);

    record_invalidated_areas(true);
    lv_tick_inc(50);
    lv_anim_refr_now();
    lv_opa_t bg_opa = lv_obj_get_style_bg_opa(obj, LV_PART_SCROLLBAR);
    TEST_ASSERT_GREATER_THAN_UINT8(LV_OPA_40, bg_opa);
    TEST_ASSERT_LESS_THAN_UINT8(LV_OPA_COVER, bg_opa);
    assert_only_scrollbars_invalidated(obj);
    record_invalidated_areas(false);

    lv_obj_delete(obj);
    lv_style_reset(&scrollbar);
    lv_style_reset(&scrollbar_scrolled);
}

/* The shadow of a scrollbar is drawn out of its area, so it must be redrawn too. */
void test_scrollbar_redraw_state_invalidates_the_scrollbar_shadow(void)
{
    lv_style_t scrollbar;
    init_scrollbar_style(&scrollbar);
    lv_style_set_shadow_width(&scrollbar, 8);
    lv_style_set_shadow_opa(&scrollbar, LV_OPA_COVER);
    lv_style_set_shadow_color(&scrollbar, lv_color_black());
    lv_style_t scrollbar_scrolled;
    lv_style_init(&scrollbar_scrolled);
    lv_style_set_shadow_color(&scrollbar_scrolled, lv_palette_main(LV_PALETTE_RED));
    lv_obj_t * obj = create_scrollable(&scrollbar, &scrollbar_scrolled);

    lv_area_t hor_area;
    lv_area_t ver_area;
    lv_obj_get_scrollbar_area(obj, &hor_area, &ver_area);
    lv_area_increase(&ver_area, 8 / 2, 8 / 2);

    record_invalidated_areas(true);
    lv_obj_add_state(obj, LV_STATE_SCROLLED);
    record_invalidated_areas(false);

    bool shadow_invalidated = false;
    for(uint32_t i = 0; i < invalidated_area_cnt && i < MAX_INVALIDATED_AREAS; i++) {
        if(lv_area_is_in(&ver_area, &invalidated_areas[i], 0)) shadow_invalidated = true;
    }
    TEST_ASSERT_TRUE(shadow_invalidated);

    lv_obj_delete(obj);
    lv_style_reset(&scrollbar);
    lv_style_reset(&scrollbar_scrolled);
}

#endif
