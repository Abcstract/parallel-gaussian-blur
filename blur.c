#include <pthread.h>
#include <stdio.h>
#include <sys/mman.h>
#include <math.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <stdlib.h>
#include <stdatomic.h>

typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned int DWORD;
typedef unsigned int LONG;

float weights[5] =
{
    0.204164f,
    0.180174f,
    0.123832f,
    0.066283f,
    0.027631f
};

struct tagBITMAPFILEHEADER
{
    WORD bfType;
    DWORD bfSize;
    WORD bfReserved1;
    WORD bfReserved2;
    DWORD bfOffBits;
};

struct tagBITMAPINFOHEADER
{
    DWORD biSize;
    LONG biWidth;
    LONG biHeight;
    WORD biPlanes;
    WORD biBitCount;
    DWORD biCompression;
    DWORD biSizeImage;
    LONG biXPelsPerMeter;
    LONG biYPelsPerMeter;
    DWORD biClrUsed;
    DWORD biClrImportant;
};

struct ThreadData
{
    int blurFactor;
    int width;
    int height;
    int realRowSize;

    BYTE *inputData;
    BYTE *horizontalData;
    BYTE *outputData;

    atomic_int nextRow;
    atomic_int nextColumn;
    pthread_barrier_t barrier;
};

void *worker(void *arg) {
    struct ThreadData *data = (struct ThreadData*) arg;

    for(int i = 0; i < (*data).blurFactor; i++) {
        BYTE *source;
        BYTE *destination;

        if(i % 2 == 0) {
            source = (*data).inputData;
            destination = (*data).outputData;
        }
        else {
            source = (*data).outputData;
            destination = (*data).inputData;
        }

        while(1) {
            int y = atomic_fetch_add(&(*data).nextRow, 1);

            if(y >= (*data).height)
                break;

            for(int x = 0; x < (*data).width; x++) {
                int pixelIndex =
                    y * (*data).realRowSize +
                    x * 3;

                float blue =
                    weights[0] * source[pixelIndex + 0];

                float green =
                    weights[0] * source[pixelIndex + 1];

                float red =
                    weights[0] * source[pixelIndex + 2];

                for(int distance = 1; distance <= 4; distance++) {
                    int left = x - distance;
                    int right = x + distance;

                    if(left < 0)
                        left = 0;

                    if(right >= (*data).width)
                        right = (*data).width - 1;

                    int leftIndex =
                        y * (*data).realRowSize +
                        left * 3;

                    int rightIndex =
                        y * (*data).realRowSize +
                        right * 3;

                    blue += weights[distance] *
                        (source[leftIndex + 0] +
                         source[rightIndex + 0]);

                    green += weights[distance] *
                        (source[leftIndex + 1] +
                         source[rightIndex + 1]);

                    red += weights[distance] *
                        (source[leftIndex + 2] +
                         source[rightIndex + 2]);
                }

                (*data).horizontalData[pixelIndex + 0] =
                    (BYTE)(blue + 0.5f);

                (*data).horizontalData[pixelIndex + 1] =
                    (BYTE)(green + 0.5f);

                (*data).horizontalData[pixelIndex + 2] =
                    (BYTE)(red + 0.5f);
            }
        }

        atomic_store(&(*data).nextColumn, 0);
        pthread_barrier_wait(&(*data).barrier);

        while(1) {
            int x = atomic_fetch_add(&(*data).nextColumn, 1);

            if(x >= (*data).width)
                break;

            for(int y = 0; y < (*data).height; y++) {
                int pixelIndex =
                    y * (*data).realRowSize +
                    x * 3;

                float blue =
                    weights[0] *
                    (*data).horizontalData[pixelIndex + 0];

                float green =
                    weights[0] *
                    (*data).horizontalData[pixelIndex + 1];

                float red =
                    weights[0] *
                    (*data).horizontalData[pixelIndex + 2];

                for(int distance = 1; distance <= 4; distance++) {
                    int above = y - distance;
                    int below = y + distance;

                    if(above < 0)
                        above = 0;

                    if(below >= (*data).height)
                        below = (*data).height - 1;

                    int aboveIndex =
                        above * (*data).realRowSize +
                        x * 3;

                    int belowIndex =
                        below * (*data).realRowSize +
                        x * 3;

                    blue += weights[distance] *
                        ((*data).horizontalData[aboveIndex + 0] +
                         (*data).horizontalData[belowIndex + 0]);

                    green += weights[distance] *
                        ((*data).horizontalData[aboveIndex + 1] +
                         (*data).horizontalData[belowIndex + 1]);

                    red += weights[distance] *
                        ((*data).horizontalData[aboveIndex + 2] +
                         (*data).horizontalData[belowIndex + 2]);
                }

                destination[pixelIndex + 0] =
                    (BYTE)(blue + 0.5f);

                destination[pixelIndex + 1] =
                    (BYTE)(green + 0.5f);

                destination[pixelIndex + 2] =
                    (BYTE)(red + 0.5f);
            }
        }

        atomic_store(&(*data).nextRow, 0);
        pthread_barrier_wait(&(*data).barrier);
    }

    return NULL;
}

int main(int argc, char *argv[]){

    if(argc != 5) {
        printf("Usage: ./blur input.bmp output.bmp blurFactor threads\n");
        return 1;
    }

    char *inputFileName = argv[1];
    char *outputFileName = argv[2];
    int blurFactor = atoi(argv[3]);
    int numThreads = atoi(argv[4]);

    if(blurFactor < 0) {
        printf("Blur factor cannot be negative.\n");
        return 1;
    }

    if(numThreads < 1 || numThreads > 4) {
        printf("Thread count must be between 1 and 4.\n");
        return 1;
    }

    FILE *inputFile = fopen(inputFileName, "rb");

    if (inputFile == NULL) {
        printf("Could not open input file.\n");
        return 1;
    }

    struct tagBITMAPFILEHEADER fileHeader;
    struct tagBITMAPINFOHEADER infoHeader;

    fread(&fileHeader.bfType, sizeof(fileHeader.bfType), 1, inputFile);
    fread(&fileHeader.bfSize, sizeof(fileHeader.bfSize), 1, inputFile);
    fread(&fileHeader.bfReserved1, sizeof(fileHeader.bfReserved1), 1, inputFile);
    fread(&fileHeader.bfReserved2, sizeof(fileHeader.bfReserved2), 1, inputFile);
    fread(&fileHeader.bfOffBits, sizeof(fileHeader.bfOffBits), 1, inputFile);

    fread(&infoHeader.biSize, sizeof(infoHeader.biSize), 1, inputFile);
    fread(&infoHeader.biWidth, sizeof(infoHeader.biWidth), 1, inputFile);
    fread(&infoHeader.biHeight, sizeof(infoHeader.biHeight), 1, inputFile);
    fread(&infoHeader.biPlanes, sizeof(infoHeader.biPlanes), 1, inputFile);
    fread(&infoHeader.biBitCount, sizeof(infoHeader.biBitCount), 1, inputFile);
    fread(&infoHeader.biCompression, sizeof(infoHeader.biCompression), 1,inputFile);
    fread(&infoHeader.biSizeImage, sizeof(infoHeader.biSizeImage), 1, inputFile);
    fread(&infoHeader.biXPelsPerMeter, sizeof(infoHeader.biXPelsPerMeter), 1 ,inputFile);
    fread(&infoHeader.biYPelsPerMeter, sizeof(infoHeader.biYPelsPerMeter), 1, inputFile);
    fread(&infoHeader.biClrUsed, sizeof(infoHeader.biClrUsed), 1, inputFile);
    fread(&infoHeader.biClrImportant, sizeof(infoHeader.biClrImportant), 1, inputFile);
    
    int rowSize = infoHeader.biWidth * 3;
    int padding = (4 - (rowSize % 4)) % 4;
    int realRowSize = rowSize + padding;
    int imageSize = realRowSize * infoHeader.biHeight;

    BYTE *imageData = malloc(imageSize);

    fread(imageData, sizeof(*imageData), imageSize, inputFile);

    struct ThreadData data;

    data.blurFactor = blurFactor;
    data.width = infoHeader.biWidth;
    data.height = infoHeader.biHeight;
    data.realRowSize = realRowSize;

    data.inputData = imageData;
    data.horizontalData = malloc(imageSize);
    data.outputData = malloc(imageSize);

    atomic_init(&data.nextRow, 0);
    atomic_init(&data.nextColumn, 0);

    pthread_barrier_init(&data.barrier, NULL, numThreads);

    pthread_t threads[numThreads];

    struct timeval start, end;

    gettimeofday(&start, NULL);

    for(int i = 0; i < numThreads; i++) {
        pthread_create(&threads[i], NULL, worker, &data);
    }

    for(int i = 0; i < numThreads; i++) {
        pthread_join(threads[i], NULL);
    }

    gettimeofday(&end, NULL);

    double timeTaken = ((end.tv_sec - start.tv_sec) +
                    (end.tv_usec - start.tv_usec) / 1000000.0);

    printf("Threads: %d\n", numThreads);
    printf("Time taken in seconds: %f\n", timeTaken);

    BYTE *result;

    if(blurFactor % 2 == 0)
        result = data.inputData;
    else
        result = data.outputData;

    FILE *outputFile = fopen(outputFileName, "wb");

    if(outputFile == NULL) {
        printf("Could not open output file.\n");
        return 1;
    }

    infoHeader.biSizeImage = imageSize;
    fileHeader.bfSize = fileHeader.bfOffBits + imageSize;

    fwrite(&fileHeader.bfType, sizeof(fileHeader.bfType), 1, outputFile);
    fwrite(&fileHeader.bfSize, sizeof(fileHeader.bfSize), 1, outputFile);
    fwrite(&fileHeader.bfReserved1, sizeof(fileHeader.bfReserved1), 1, outputFile);
    fwrite(&fileHeader.bfReserved2, sizeof(fileHeader.bfReserved2), 1, outputFile);
    fwrite(&fileHeader.bfOffBits, sizeof(fileHeader.bfOffBits), 1, outputFile);

    fwrite(&infoHeader.biSize, sizeof(infoHeader.biSize), 1, outputFile);
    fwrite(&infoHeader.biWidth, sizeof(infoHeader.biWidth), 1, outputFile);
    fwrite(&infoHeader.biHeight, sizeof(infoHeader.biHeight), 1, outputFile);
    fwrite(&infoHeader.biPlanes, sizeof(infoHeader.biPlanes), 1, outputFile);
    fwrite(&infoHeader.biBitCount, sizeof(infoHeader.biBitCount), 1, outputFile);
    fwrite(&infoHeader.biCompression, sizeof(infoHeader.biCompression), 1, outputFile);
    fwrite(&infoHeader.biSizeImage, sizeof(infoHeader.biSizeImage), 1, outputFile);
    fwrite(&infoHeader.biXPelsPerMeter, sizeof(infoHeader.biXPelsPerMeter), 1, outputFile);
    fwrite(&infoHeader.biYPelsPerMeter, sizeof(infoHeader.biYPelsPerMeter), 1, outputFile);
    fwrite(&infoHeader.biClrUsed, sizeof(infoHeader.biClrUsed), 1, outputFile);
    fwrite(&infoHeader.biClrImportant, sizeof(infoHeader.biClrImportant), 1, outputFile);

    fwrite(result, sizeof(*result), infoHeader.biSizeImage, outputFile);

    fclose(inputFile);
    fclose(outputFile);

    pthread_barrier_destroy(&data.barrier);

    free(data.inputData);
    free(data.horizontalData);
    free(data.outputData);

    return 0;
}