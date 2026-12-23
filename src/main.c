// #include <gtk/gtk.h>

// static void activate(GtkApplication *app, gpointer user_data)
// {
//     GtkWidget *win = gtk_application_window_new(app);
//     gtk_window_set_title(GTK_WINDOW(win), "我的页面");
//     gtk_window_set_default_size(GTK_WINDOW(win), 400, 300);
//     gtk_window_present(GTK_WINDOW(win));
// }

// int main(int argc, char **argv)
// {
//     GtkApplication *app = gtk_application_new("com.test.mypage", G_APPLICATION_DEFAULT_FLAGS);
//     g_signal_connect(app, "activate", G_CALLBACK(activate), NULL);
//     int s = g_application_run(G_APPLICATION(app), argc, argv);
//     g_object_unref(app);
//     return s;
// }

#include <stdio.h>
#include <gui.c>
#include <record.c>
#include <input.c>
#include <find.c>
#include <storage.c>

int main(void)
{

    return 0;
}
