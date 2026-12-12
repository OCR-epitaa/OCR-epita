#include "../include/Image_processing.h"
#include <stdint.h>

#define PI_VALUE 3.14159265358979323846

struct Image *image_load(const char *path) {
	// prend un chemin en argument, une image et renvoie une struct image
    SDL_Surface *S_pas_cool = IMG_Load(path); // load l'image brute en fonction de son format
    if (!S_pas_cool) {
        return NULL; // erreur sur le chemin probablement ou pas assez de mémoire
    }
    SDL_Surface *S = SDL_ConvertSurfaceFormat(S_pas_cool, SDL_PIXELFORMAT_RGB24, 0); // Convertit dans un format utilisable sinon c'est chiant
    SDL_FreeSurface(S_pas_cool); // on libère le truc pas cool sinon je me fais taper sur les doigts
    if (!S) {
        return NULL; // Normalement ça arrive que si il y a pas assez d'espace dans la mémoire, si tu codes pas sur un toaster tu devrais pas avoir ça
    }
    struct Image *img = malloc(sizeof(struct Image)); // notre image vierge où on va mettre les infos qu'on récupère
    if (!img) {
	    return NULL; // problèmes problèmes
    }
    img->width = S->w; // copie la largeur
    img->height = S->h; // copie la hauteur
    img->pixels = malloc(img->width * img->height); // initialize l'array qui contient les pixels en valeur de gris
    if (!img->pixels) {
	    return NULL; // problèmes problèmes
    }

    if (SDL_LockSurface(S) != 0) { // les tutos disaient d'utiliser ça mais jsp pk et ça marche pas sans donc mashallah
	SDL_FreeSurface(S);
	return NULL;
    }
    // la partie chiante c'est là
    Uint8 *src = S->pixels; // Uint8 c'est comme ça que sont stockés les pixlels dans la surface, c'est un tableau de int sur 8bites et là on se met au début du bazar
    for (int y = 0; y < img->height; y++) { // parcours la hauteur
        Uint8 *row = src + y * S->pitch; // jsp gros, c'eest intankable ça cassais tout quand je mettais width à la place. Le tuto m'a dit tu fais ça, j'ai fait ça. Ne questionnons pas le tuto Indien
		// mais en gros ça permet d'aller au début de la row qu'on veut à chaque fois : src le pointeur du début + y le numéro de la raw qu'on visite * surf->pitch le nb d'octet réel par ligne, c'est untankable jpp aled
        for (int x = 0; x < img->width; x++) { // parcours la largeur
            Uint8 r = row[x * 3 + 0]; // récupère la valeur rouge du pixel
            Uint8 g = row[x * 3 + 1]; // récupère la valeur verte du pixel
            Uint8 b = row[x * 3 + 2]; // récupère la valeur bleue du pixel
            img->pixels[y * img->width + x] = (Uint8)(round(0.299 * r + 0.587 * g + 0.114 * b)); // j'en ai marre
	    // Alors ça c'est la formule mathématique pour convertir en niveau de gris, jsp pas trop pk mais ça a l'air de marcher donc pk pas
	    // et (Uint8) c'est un peu comme str() en python, ça force la structure
        }
    }
    SDL_UnlockSurface(S); // pareil
    SDL_FreeSurface(S); // libère pour pas avoir de fuites de mémoire

    return img; // oe ououuououuohouhouhuou enfin
}

int image_save(const struct Image *img, const char *path) {
	SDL_Surface *S = SDL_CreateRGBSurfaceWithFormatFrom( // crée une surface
			img->pixels, // transmet le pointeur du début de l'array
			img->width, // la largeur
			img->height, // la hauteur
			8, // la taille d'une valeur, 1 octet, un nombre entre 0-255, une nuance de gris
			img->width, // ici c'est le pitch mais vu qu'il n'y a pas de padding c'est la meme chose que la width
			SDL_PIXELFORMAT_INDEX8 // c'est le format qu'il faut pose pas de question
	);
	if (!S) {
		SDL_FreeSurface(S);
		return -1;
	}
	// La faut faire un genre de palette de couleurs pour associée chaque valeur de pixels en un couleur rgba
	SDL_Color palette[256];
	for (size_t i = 0; i < 256; i++) {
		palette[i] = (SDL_Color){ 
			.r = i,
			.g = i,
			.b = i,
			.a = 255 
		}; // ça fait du gris en gros
	}
	if (SDL_SetPaletteColors(S->format->palette, palette, 0, 256) != 0) {
		SDL_FreeSurface(S);
		return -1;
	}
	
	if (IMG_SavePNG(S, path) != 0) {
		SDL_FreeSurface(S);
		return -1;
	};

	SDL_FreeSurface(S);
	return 0;
}

struct Image *image_from_surface(SDL_Surface *surface)
{
    struct Image *image;
    int bytes_per_pixel;
    int x;
    int y;

    if (surface == NULL || surface->pixels == NULL ||
            surface->w <= 0 || surface->h <= 0)
        return NULL;
    if ((size_t)surface->w > SIZE_MAX / (size_t)surface->h)
        return NULL;
    bytes_per_pixel = surface->format->BytesPerPixel;
    if (bytes_per_pixel < 1 || bytes_per_pixel > 4)
        return NULL;

    image = malloc(sizeof(*image));
    if (image == NULL)
        return NULL;
    image->width = surface->w;
    image->height = surface->h;
    image->pixels = malloc((size_t)image->width * (size_t)image->height);
    if (image->pixels == NULL) {
        free(image);
        return NULL;
    }

    if (SDL_MUSTLOCK(surface) && SDL_LockSurface(surface) != 0) {
        image_free(image);
        return NULL;
    }
    for (y = 0; y < image->height; y++) {
        const Uint8 *row = (const Uint8 *)surface->pixels +
            (size_t)y * (size_t)surface->pitch;

        for (x = 0; x < image->width; x++) {
            Uint32 pixel = 0;
            Uint8 red;
            Uint8 green;
            Uint8 blue;

            memcpy(&pixel, row + (size_t)x * (size_t)bytes_per_pixel,
                (size_t)bytes_per_pixel);
            SDL_GetRGB(pixel, surface->format, &red, &green, &blue);
            image->pixels[(size_t)y * (size_t)image->width + (size_t)x] =
                (Uint8)((299 * red + 587 * green + 114 * blue + 500) /
                    1000);
        }
    }
    if (SDL_MUSTLOCK(surface))
        SDL_UnlockSurface(surface);
    return image;
}

void image_free(struct Image *img) {
	if (!img) {
		return;
	}
	free(img->pixels);
	free(img);
}

int automatic_threshold_calculator (const struct Image *img) {
  // Check if img is NULL
  if (!img) {
    return -1;
  }

  // Initialize an histogram
  long hist[256] = {0};

  long total_values = 0;
  long nb_pixels = (long)img->width * img->height;
  // Fills the histogram
  for (int row = 0; row < img->height; row++) {
    for (int col = 0; col < img->width; col++) {
      int val = (img->pixels)[row * img->width + col];
      hist[val]++;
      total_values += val;
    }
  }

  // Calculate the actual otsu threshold
  int t;
  int max_t = 128;
  double max = 0.0;

  long nb_pixels_dark = 0;
  long nb_pixels_light = nb_pixels;

  long sum_dark = 0;
  long sum_light = total_values;

  for (t = 0; t < 256; t++) {
    if (nb_pixels_light > 0 && nb_pixels_dark > 0) {
      double moy_light = (double)sum_light / (double)nb_pixels_light;
      double moy_dark = (double)sum_dark / (double)nb_pixels_dark;
      if (max < nb_pixels_light * nb_pixels_dark * (moy_light - moy_dark) * (moy_light - moy_dark)) {
        max = (double)nb_pixels_light * (double)nb_pixels_dark * (moy_light - moy_dark) * (moy_light - moy_dark);
        max_t = t;
      }
    }
    nb_pixels_dark += hist[t];
    nb_pixels_light = nb_pixels - nb_pixels_dark;

    sum_dark += hist[t] * t;
    sum_light = total_values - sum_dark;
  }
  
  return max_t;
}

struct Image *image_binarize(const struct Image *img, int threshold) {
  // Check if img is NULL
  if (!img) {
    return NULL;
  }

  // Initizilaize the new struct Image
  struct Image *result = malloc(sizeof(struct Image));
  if (!result) {
    return NULL;
  }
  
  result->width = img->width;
  result->height = img->height;
  result->pixels = malloc(img->width * img->height);
  if (!(result->pixels)) {
    free(result);
    return NULL;
  }

  // Sets up the right pixels color
  for (int row = 0; row < img->height; row++) {
    // Goes through each row
    for (int col = 0; col < img->width; col++) {
      // Goes through each column
      if ((img->pixels)[row * img->width + col] < threshold) {
        // if the gray is below the threshold then turn black
        (result->pixels)[row * img->width + col] = 0;
      } else {
        // if the gray is above the threshold, then turn white
        (result->pixels)[row * img->width + col] = 255;
      }
    }
  }

  return result;
}

struct Image *image_crop(const struct Image *img, int x, int y, int w, int h) {
  // Checks if img is NULL or if an argument is incorrect
  if (!img || x < 0 || y < 0 || w <= 0 || h <= 0) {
    return NULL;
  }

  // Checks if out of bounds
  int width = img->width;
  int height = img->height;
  if (x > width - w || y > height - h) {
    return NULL;
  }

  // Initialize the struct Image that will be returned
  struct Image *result = malloc(sizeof(struct Image));
  if (!result) {
    return NULL;
  }
  result->width = w;
  result->height = h;
  result->pixels = malloc(w * h);
  if (!(result->pixels)) {
    free(result);
    return NULL;
  }

  // Builds the image
  for (int row = 0; row < h; row++) {
    for (int col = 0; col < w; col++) {
      (result->pixels)[row * w + col] = (img->pixels)[(row + y) * width + col + x];
    }
  }

  return result;
}

/*
struct Image *image_resize(const struct Image *img, int new_width, int new_height) {
  struct Image *result = malloc(sizeof(struct Image));
  if (!result || new_width == 0 || new_height == 0) {
    return NULL;
  }
  result->width = new_width;
  result->height = new_height;
  result->pixels = malloc(new_width * new_height);
  if (!pixels) {
    free(result);
    return NULL;
  }

  double scale_x = (double)img->width / (double)new_width;
  double scale_y = (double)img->height / (double)new_height;

  for (int row = 0; row < new_height; row++) {
    for (int col = 0; col < new_width; col++) {
      double srcx = ((double)row + 0.5) * scale_x - 0.5;
      double srcy = ((double)col + 0.5) * scale_y - 0.5;
      (result->pixels)[row * new_width + col] = (img->pixels)[srcy * img->width + srcx];
    }
  }

  return result;
}
*/ 
struct Image *image_rotate(const struct Image *img, double angle_deg) {
    // Check for invalid parameter
    if (!img || img->pixels == NULL || img->width <= 0 || img->height <= 0) {
        return NULL;
    }

    // Initialize the result image
    int width = img->width;
    int height = img->height;
    struct Image *result = malloc(sizeof(struct Image));
    if (!result) {
        return NULL;
    }
    result->width = width;
    result->height = height;
    
    // Set up the result image 
    size_t size = (size_t)width * height;
    result->pixels = malloc(size);
    if (!(result->pixels)) {
        free(result);
        return NULL;
    }

    // Fill the result image with white to cover for added pixels 
    for (size_t i = 0; i < size; i++) {
      (result->pixels)[i] = 255;
    }

    // Convert degrees to radians
    double ang_rad = angle_deg * PI_VALUE / 180.0;
    double cos_ang = cos(ang_rad);
    double sin_ang = sin(ang_rad);

    // Image centers
    double cx = width / 2.0;
    double cy = height / 2.0;

    // Fills the result image
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            // Oe
            double dx = x - cx;
            double dy = y - cy;

            // j'ai envie de pleurer
            double sx_f = dx * cos_ang + dy * sin_ang + cx;
            double sy_f = -dx * sin_ang + dy * cos_ang + cy;

            // Trouve le point le plus proche
            long sx = lround(sx_f);
            long sy = lround(sy_f);

            // Check si ça dépasse les bords de l'image
            if (sx >= 0 && sx < width && sy >= 0 && sy < height) {
                result->pixels[(size_t)y * width + x] = img->pixels[(size_t)sy * width + sx];
            }
        }
    }

    // Alors en gros on parcours l'immage result et on déduit quel couleur doit être où en observant l'image source
    return result;
}


static double skew_score(const struct Image *img, double cos_ang, double sin_ang, long *profile, int size) {
    int half = size / 2;
    double cx = img->width / 2.0;
    double cy = img->height / 2.0;

    memset(profile, 0, (size_t)size * sizeof(long));

    for (int y = 0; y < img->height; y++) {
        for (int x = 0; x < img->width; x++) {
            // Only ink (dark) pixels count
            if (img->pixels[(size_t)y * img->width + x] >= 128) {
                continue;
            }

            // Row where this pixel would land after the rotation
            // (same convention as image_rotate)
            double dx = x - cx;
            double dy = y - cy;
            double y_rot = dx * sin_ang + dy * cos_ang;

            long row = lround(y_rot) + half;
            if (row >= 0 && row < size) {
                profile[row]++;
            }
        }
    }

    // The sum of squares is enough: the number of ink pixels is the same
    // for every angle, so it ranks angles like the variance does
    double score = 0.0;
    for (int i = 0; i < size; i++) {
        score += (double)profile[i] * (double)profile[i];
    }
    return score;
}

double image_detect_skew(const struct Image *img) {
    // Detect invalid parameter
    if (!img || !img->pixels || img->width <= 0 || img->height <= 0) {
        return 0.0;
    }

    // Setup useful variables
    int height = img->height;
    int width = img->width;

    // A rotated pixel is at most half a diagonal away from the center
    double cx = width / 2.0;
    double cy = height / 2.0;
    int half = (int)ceil(sqrt(cx * cx + cy * cy)) + 1;
    int size = 2 * half + 1;
    long *profile = calloc((size_t)size, sizeof(long));
    if (!profile) {
        return 0.0;
    }

    // First calculate the approximate optimized angle to the 1.0 precision
    double angle_deg = -45.0;
    double result = 0.0;
    double best_score = -1.0;

    for (; angle_deg <= 45.0; angle_deg += 1.0) {
        // Convert degrees to radians
        double ang_rad = angle_deg * PI_VALUE / 180.0;
        double cos_ang = cos(ang_rad);
        double sin_ang = sin(ang_rad);

        double score = skew_score(img, cos_ang, sin_ang, profile, size);
        if (score > best_score) {
            best_score = score;
            result = angle_deg;
        }
    }

    // A score of 0 means FF, it's more or less a blank image
    if (best_score <= 0.0) {
        free(profile);
        return 0.0;
    }

    // Then calculate the optimized angle to the 0.1 precision
    double rounded_angle = result;
    angle_deg = result - 0.5;
    best_score = -1.0;

    for (; angle_deg <= rounded_angle + 0.5 + 1e-9; angle_deg += 0.1) {
        // Convert degrees to radians
        double ang_rad = angle_deg * PI_VALUE / 180.0;
        double cos_ang = cos(ang_rad);
        double sin_ang = sin(ang_rad);

        double score = skew_score(img, cos_ang, sin_ang, profile, size);
        if (score > best_score) {
            best_score = score;
            result = angle_deg;
        }
    }

    free(profile);

    // If the skew is too low, rotating the image might make it more blurry
    // and it is not worth risking it
    if (fabs(result) < 0.2) {
        return 0.0;
    }

    // returns the optimized angle
    return result;
}


// Noise reduction ( Median Filter )

// Returns the median of the 9 values of a 3x3 window.
// The array ( window ) is sorted with an insertion sort,
// then the middle value is returned.

static unsigned char median(unsigned char *arr)
{
    for (int i = 1; i < 9; ++i) {
        unsigned char key = arr[i];
        int j = i - 1;

        /* Move elements of arr[0..i-1], that are
           greater than key, to one position ahead
           of their current position */
        while (j >= 0 && arr[j] > key) {
            arr[j + 1] = arr[j];
            j = j - 1;
        }
        arr[j + 1] = key;
    }
    return arr[4];
}

// Median filter: each pixel takes the median value of its 3x3 neighbourhood.
// It removes isolated dots ("salt and pepper" noise) while keeping the
// edges of the letters sharp.
// Returns a NEW image (img is not modified), NULL on error.
struct Image *image_denoise(const struct Image *img)
{

    if (!img || !img->pixels || img->width <= 0 || img->height <= 0) {
        return NULL;
    }

    int width = img->width;
    int height = img->height;
    size_t size = (size_t)width * height;

    struct Image *result = malloc(sizeof(struct Image));
    if (!result) {
        return NULL;
    }
    result->width = width;
    result->height = height;
    result->pixels = malloc(size);
    if (!result->pixels) {
        free(result);
        return NULL;
    }

    // Start from a copy: the border pixels do not have a full 3x3
    // neighbourhood, so they are kept as they are
    memcpy(result->pixels, img->pixels, size);

    // Goes through every inner pixel 
    for (int y = 1; y < height - 1; y++) {
        for (int x = 1; x < width - 1; x++) {

            // The 3x3 window that we filter with median
            unsigned char grid[9];
            int index_g = 0;

            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    grid[index_g] = img->pixels[(size_t)(y + dy) * width + (x + dx)];
                    index_g++;
                }
            }

            // Replace the pixel by the median of its window
            result->pixels[(size_t)y * width + x] = median(grid);
        }
    }

    return result;
}


struct Image *image_enhance_contrast(const struct Image *img) {
    // Check for invalid parameters
    if (!img || !img->pixels || img->width <= 0 || img->height <= 0) {
        return NULL;
    }

    size_t size = (size_t)img->width * img->height;

    // Find the minimum and maximum pixel values
    int min = 255;
    int max = 0;

    for (size_t i = 0; i < size; i++) {
        int pixel = img->pixels[i];

        if (pixel < min) {
            min = pixel;
        }
        if (pixel > max) {
            max = pixel;
        }
    }

    // Initialize the resulting image
    struct Image *result = malloc(sizeof(struct Image));
    if (!result) {
        return NULL;
    }

    result->width = img->width;
    result->height = img->height;
    result->pixels = malloc(size);

    if (!result->pixels) {
        free(result);
        return NULL;
    }

    // Avoid division by zero for uniform images
    if (min == max) {
        memcpy(result->pixels, img->pixels, size);
        return result;
    }

    // Stretch pixel intensities to the full grayscale range
    for (size_t i = 0; i < size; i++) {
        int pixel = img->pixels[i];

        result->pixels[i] = (pixel - min) * 255 / (max - min);
    }

    return result;
}

/* Allocates an empty grayscale image. */
static struct Image *allocate_gray_image(int width, int height)
{
    struct Image *result = malloc(sizeof(struct Image));

    if (!result)
        return NULL;

    result->width = width;
    result->height = height;
    result->pixels = malloc((size_t)width * height);

    if (!result->pixels) {
        free(result);
        return NULL;
    }

    return result;
}

/* Applies a horizontal or vertical morphological filter. */
static void morphology_pass(const struct Image *src,
        struct Image *dst, int radius, int horizontal,
        int dilation)
{
    int width = src->width;
    int height = src->height;

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            int value = dilation ? 0 : 255;
            int center = horizontal ? x : y;
            int limit = horizontal ? width : height;

            int start = center > radius ? center - radius : 0;
            int end = radius < limit - 1 - center
                ? center + radius : limit - 1;

            for (int k = start; k <= end; k++) {
                int nx = horizontal ? k : x;
                int ny = horizontal ? y : k;

                int pixel = src->pixels[(size_t)ny * width + nx];

                if (dilation && pixel > value)
                    value = pixel;

                if (!dilation && pixel < value)
                    value = pixel;
            }

            dst->pixels[(size_t)y * width + x] = value;
        }
    }
}

/* Estimates the background and compensates for illumination. */
struct Image *image_normalize_background(
        const struct Image *img, int radius)
{
    if (!img || !img->pixels || radius < 1
            || img->width <= 0 || img->height <= 0)
        return NULL;

    struct Image *temp = allocate_gray_image(
            img->width, img->height);

    struct Image *background = allocate_gray_image(
            img->width, img->height);

    if (!temp || !background) {
        if (temp)
            image_free(temp);
        if (background)
            image_free(background);
        return NULL;
    }

    /* Dilation: horizontal and vertical passes. */
    morphology_pass(img, temp, radius, 1, 1);
    morphology_pass(temp, background, radius, 0, 1);

    /* Erosion: horizontal and vertical passes. */
    morphology_pass(background, temp, radius, 1, 0);
    morphology_pass(temp, background, radius, 0, 0);

    size_t size = (size_t)img->width * img->height;

    /* Compensate for local background intensity. */
    for (size_t i = 0; i < size; i++) {
        int pixel = img->pixels[i];
        int bg = background->pixels[i];

        if (bg == 0)
            bg = 1;

        int value = pixel * 255 / bg;

        if (value > 255)
            value = 255;

        temp->pixels[i] = value;
    }

    image_free(background);

    return temp;
}

/* Creates a normalized one-dimensional Gaussian kernel. */
static double *create_gaussian_kernel(int window_size)
{
    double *kernel = malloc(
            (size_t)window_size * sizeof(double));

    if (!kernel)
        return NULL;

    int radius = window_size / 2;
    double sigma = 0.3 * (radius - 1) + 0.8;
    double sum = 0.0;

    for (int i = 0; i < window_size; i++) {
        double x = i - radius;

        kernel[i] = exp(-(x * x) / (2.0 * sigma * sigma));
        sum += kernel[i];
    }

    for (int i = 0; i < window_size; i++)
        kernel[i] /= sum;

    return kernel;
}

/* Clamps a coordinate to the image boundaries. */
static int clamp_coordinate(int value, int limit)
{
    if (value < 0)
        return 0;

    if (value >= limit)
        return limit - 1;

    return value;
}

/* Computes a local threshold using Gaussian-weighted averages. */
struct Image *image_binarize_adaptive(
        const struct Image *img, int window_size, int constant)
{
    if (!img || !img->pixels
            || img->width <= 0 || img->height <= 0
            || window_size < 3 || window_size % 2 == 0
            || constant < 0 || constant > 255)
        return NULL;

    int width = img->width;
    int height = img->height;
    int radius = window_size / 2;

    size_t size = (size_t)width * height;

    double *kernel = create_gaussian_kernel(window_size);
    double *temp = malloc(size * sizeof(double));

    struct Image *result = allocate_gray_image(width, height);

    if (!kernel || !temp || !result) {
        free(kernel);
        free(temp);

        if (result)
            image_free(result);

        return NULL;
    }

    /* Horizontal Gaussian convolution. */
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            double sum = 0.0;

            for (int k = -radius; k <= radius; k++) {
                int nx = clamp_coordinate(x + k, width);

                sum += kernel[k + radius]
                    * img->pixels[(size_t)y * width + nx];
            }

            temp[(size_t)y * width + x] = sum;
        }
    }

    /* Vertical convolution and adaptive thresholding. */
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            double sum = 0.0;

            for (int k = -radius; k <= radius; k++) {
                int ny = clamp_coordinate(y + k, height);

                sum += kernel[k + radius]
                    * temp[(size_t)ny * width + x];
            }

            size_t index = (size_t)y * width + x;
            double threshold = sum - constant;

            result->pixels[index] =
                img->pixels[index] < threshold ? 0 : 255;
        }
    }

    free(kernel);
    free(temp);

    return result;
}