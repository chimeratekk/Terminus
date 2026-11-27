#ifndef BOARD_H_
#define BOARD_H_

#define USE_THREADS
#define USE_LOG

// Log
//
#ifdef USE_LOG
	#define LOG_MSG_SIZE 				(120-15)					// Max Size of Message in Log Entry (15 is the Entry Overhead)
	#define LOG_BUFFER_SIZE				(ONE_MEG*2)					// Overall size of Log
#endif

#endif /* BOARD_H_ */
